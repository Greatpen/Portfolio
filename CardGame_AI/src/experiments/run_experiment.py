import csv
import datetime
import hashlib
import itertools
import json
import os
import re
import subprocess
import sys
import unicodedata
from collections import defaultdict
from pathlib import Path

# フォルダパスの設定
EXPERIMENTS_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.dirname(EXPERIMENTS_DIR)
CARDGAME_PROJ_PATH = os.path.join(PROJECT_ROOT, "CardGame", "CardGame.csproj")
CARDS_JSON_PATH = os.path.join(PROJECT_ROOT, "CardGame", "Cards.json")
LOG_PROCESSOR_PATH = os.path.join(PROJECT_ROOT, "analysis", "io", "log_processor.py")
ANALYZE_SCRIPT_PATH = os.path.join(PROJECT_ROOT, "analysis", "report", "analyze.py")
RESULTS_DIR = os.path.join(EXPERIMENTS_DIR, "results")

WIN_REASON_MAP = {
    "Points": "points",
    "NoMonsters": "no_monster",
    "NoActiveMonster": "no_monster",
    "DeckOut": "deck_out",
    "MaxTurnsExceeded": "turn_limit",
}

ACTION_TYPE_MAP = {
    "SetupActive": "play_active",
    "PlayToBench": "play_basic",
    "Evolve": "evolve",
    "UseItem": "play_trainer",
    "Attack": "attack",
    "SwitchMonster": "switch_monster",
    "EndTurn": "end_turn",
}

USE_ACTION_TYPES = {"SetupActive", "PlayToBench", "Evolve", "UseItem"}
PLAYER_HASH_RE = re.compile(r"\[P([01]):pt=(\d+),A=([^,]+),")


def decode_output(data: bytes) -> str:
    """Windows環境での文字化けを防ぐためUTF-8/CP932を自動判定してデコードする"""
    if not data:
        return ""
    for enc in ("utf-8", "cp932"):
        try:
            return data.decode(enc)
        except UnicodeDecodeError:
            continue
    return data.decode("utf-8", errors="replace")


def display_width(text: str) -> int:
    """全角文字を幅2として文字列の表示幅を計算する"""
    return sum(2 if unicodedata.east_asian_width(ch) in ("F", "W", "A") else 1 for ch in text)


def pad_left(text: str, width: int) -> str:
    return text + " " * max(0, width - display_width(text))


def pad_right(text: str, width: int) -> str:
    return " " * max(0, width - display_width(text)) + text


def load_config(config_path):
    with open(config_path, "r", encoding="utf-8") as f:
        return json.load(f)


def load_card_catalog(cards_json_path):
    """Cards.json からデッキ構成・カード種別・技ダメージ・攻撃バフ値を読み込む"""
    with open(cards_json_path, "r", encoding="utf-8") as f:
        data = json.load(f)

    id_to_name = {}
    card_kind = {}
    attack_base_damage = {}
    attack_name_fallback = {}
    attack_to_monster = {}
    attack_up_items = {}

    for m in data.get("Monsters", []):
        m_id = m["Id"]
        m_name = m["Name"]
        id_to_name[m_id] = m_name
        card_kind[m_name] = "モンスター"
        for atk in m.get("Attacks", []):
            atk_name = atk["Name"]
            dmg = int(atk.get("Damage", 0))
            for eff in atk.get("Effects", []):
                if eff.get("Type") == "ExtraDamage":
                    dmg += int(eff.get("Value", 0))
            attack_base_damage[(m_name, atk_name)] = dmg
            attack_name_fallback[atk_name] = dmg
            attack_to_monster[atk_name] = m_name

    for it in data.get("Items", []):
        i_id = it["Id"]
        i_name = it["Name"]
        id_to_name[i_id] = i_name
        card_kind[i_name] = "アイテム"
        if it.get("EffectType") == "AttackUp":
            attack_up_items[i_name] = int(it.get("Value", 0))

    deck_cards = {}
    for d in data.get("Decks", []):
        d_name = d["Name"]
        names = []
        seen = set()
        for cid in d.get("CardIds", []):
            cname = id_to_name.get(cid)
            if cname and cname not in seen:
                seen.add(cname)
                names.append(cname)
        deck_cards[d_name] = names

    return {
        "card_kind": card_kind,
        "deck_cards": deck_cards,
        "attack_base_damage": attack_base_damage,
        "attack_name_fallback": attack_name_fallback,
        "attack_to_monster": attack_to_monster,
        "attack_up_items": attack_up_items,
    }


def parse_board_hash(board_hash: str) -> dict:
    """board_hash から各プレイヤーのポイント・Activeモンスター名・HP・シールドを抽出する"""
    parsed = {}
    for match in PLAYER_HASH_RE.finditer(board_hash or ""):
        p_idx = int(match.group(1))
        points = int(match.group(2))
        active_str = match.group(3)
        if active_str == "None":
            parsed[p_idx] = {"points": points, "name": None, "hp": 0, "shield": 0}
        else:
            parts = active_str.split(":")
            name = parts[0] if len(parts) > 0 else None
            hp = int(parts[1]) if len(parts) > 1 and parts[1].isdigit() else 0
            shield = 0
            if len(parts) > 4 and parts[4].startswith("S") and parts[4][1:].isdigit():
                shield = int(parts[4][1:])
            parsed[p_idx] = {"points": points, "name": name, "hp": hp, "shield": shield}
    return parsed


def calc_file_hash(file_path):
    h = hashlib.sha256()
    with open(file_path, "rb") as f:
        for chunk in iter(lambda: f.read(8192), b""):
            h.update(chunk)
    return h.hexdigest()[:8]


def save_experiment_metadata(config, timestamp, output_dir):
    card_hash = calc_file_hash(CARDS_JSON_PATH) if os.path.exists(CARDS_JSON_PATH) else "unknown"
    metadata = {
        "timestamp": timestamp,
        "config": config,
        "card_parameter_version": f"Cards.json-{card_hash}",
    }
    os.makedirs(output_dir, exist_ok=True)
    meta_path = os.path.join(output_dir, "metadata.json")
    with open(meta_path, "w", encoding="utf-8") as f:
        json.dump(metadata, f, indent=2, ensure_ascii=False)
    return output_dir


def build_cardgame():
    """最初に1回だけC#プロジェクトをビルドする（成功時は1行だけ表示）"""
    print("ビルド中...", end=" ", flush=True)
    res = subprocess.run(["dotnet", "build", CARDGAME_PROJ_PATH], capture_output=True)
    if res.returncode != 0:
        print("失敗")
        print(decode_output(res.stdout), file=sys.stderr)
        print(decode_output(res.stderr), file=sys.stderr)
        return False
    print("OK")
    return True


def run_single_pair(ai, deck1, deck2, matches, seed, parallel, raw_out_dir):
    """1組の対戦を実行し、詳細ログはファイルへ保存して結果行だけ表示する"""
    os.makedirs(raw_out_dir, exist_ok=True)
    args = [
        "dotnet", "run", "--no-build", "--project", CARDGAME_PROJ_PATH,
        "--",
        "--ai1", ai,
        "--deck1", deck1,
        "--ai2", ai,
        "--deck2", deck2,
        "--matches", str(matches),
        "--seed", str(seed),
        "--out-dir", raw_out_dir,
        "--cards", CARDS_JSON_PATH,
    ]
    if parallel:
        args.extend(["--parallel", str(parallel)])

    res = subprocess.run(args, capture_output=True)
    stdout = decode_output(res.stdout)
    stderr = decode_output(res.stderr)

    Path(raw_out_dir, "runner.log").write_text(stdout + ("\n" + stderr if stderr else ""), encoding="utf-8")

    if res.returncode != 0:
        print(stdout, file=sys.stderr)
        print(stderr, file=sys.stderr)
        raise subprocess.CalledProcessError(res.returncode, args)

    summary_lines = [line.strip() for line in stdout.splitlines() if "[Runner完了]" in line]
    if summary_lines:
        summary = summary_lines[-1].split(" | 出力先:")[0]
        print(f"  {summary}")


def run_log_processor(raw_out_dir, expected_matches):
    """担当Aの検証を実行し、自動リプレイはファイルへ保存してサマリ行だけ表示する"""
    env = os.environ.copy()
    env["PYTHONUTF8"] = "1"
    args = [
        sys.executable,
        LOG_PROCESSOR_PATH,
        "--log-dir", raw_out_dir,
        "--expected-matches", str(expected_matches),
    ]
    res = subprocess.run(args, cwd=PROJECT_ROOT, env=env, capture_output=True)
    stdout = decode_output(res.stdout)
    stderr = decode_output(res.stderr)

    Path(raw_out_dir, "processor.log").write_text(stdout + ("\n" + stderr if stderr else ""), encoding="utf-8")

    if res.returncode != 0:
        print(stdout, file=sys.stderr)
        print(stderr, file=sys.stderr)
        raise subprocess.CalledProcessError(res.returncode, args)

    for line in stdout.splitlines():
        s = line.strip()
        if s.startswith(("[警告]", "[異常検出サマリ]")):
            print(f"  {s}")


def convert_pair_logs(raw_out_dir, root_out_dir, pair_tag, next_game_id, card_catalog, card_stats_acc):
    """
    Aさん形式をBさん形式へ変換しつつ、各カードの攻撃ダメージ復元と
    カード別使用率・与ダメージ集計用のデータを蓄積する。
    """
    raw_path = Path(raw_out_dir)
    root_path = Path(root_out_dir)
    matches_path = raw_path / "matches.jsonl"
    actions_path = raw_path / "actions.jsonl"

    games_out = root_path / f"games_{pair_tag}.jsonl"
    events_out = root_path / f"events_{pair_tag}.jsonl"

    local_to_global_id = {}
    match_meta = {}

    with matches_path.open("r", encoding="utf-8") as fin, games_out.open("w", encoding="utf-8") as fout:
        for line in fin:
            if not line.strip():
                continue
            rec = json.loads(line)
            local_id = rec["match_id"]
            global_id = next_game_id
            next_game_id += 1
            local_to_global_id[local_id] = global_id

            match_meta[local_id] = {
                "decks": [rec["deck1"], rec["deck2"]],
                "agents": [rec["ai1"], rec["ai2"]],
            }
            for p_idx in (0, 1):
                ai_name = rec[f"ai{p_idx + 1}"]
                deck_name = rec[f"deck{p_idx + 1}"]
                card_stats_acc["deck_games"][(ai_name, deck_name)] += 1

            flags = []
            win_reason_raw = rec.get("win_reason", "")
            winner = rec.get("winner")
            if win_reason_raw == "MaxTurnsExceeded" or (winner is None and win_reason_raw != "SimultaneousDraw"):
                flags.append("unfinished")
            if rec.get("max_repeated_state_count", 0) >= 3:
                flags.append("board_loop")
            if rec.get("max_no_attack_turns", 0) >= 6:
                flags.append("lock")
            if rec.get("total_turns", 999) <= 2:
                flags.append("too_short")

            game_obj = {
                "game_id": global_id,
                "decks": [rec["deck1"], rec["deck2"]],
                "agents": [rec["ai1"], rec["ai2"]],
                "first_player": rec["first_player"],
                "winner": winner,
                "turns": rec["total_turns"],
                "win_reason": WIN_REASON_MAP.get(win_reason_raw, win_reason_raw),
                "flags": flags,
            }
            fout.write(json.dumps(game_obj, ensure_ascii=False) + "\n")

    if actions_path.exists():
        # match_id ごとの直前盤面・一時攻撃バフ・試合内使用済みカードを追跡
        prev_board_by_match = {}
        temp_atk_bonus = defaultdict(int)
        used_in_match = set()  # (local_match_id, player_idx, card_name)

        attack_base = card_catalog["attack_base_damage"]
        attack_fallback = card_catalog["attack_name_fallback"]
        attack_to_monster = card_catalog["attack_to_monster"]
        attack_up_items = card_catalog["attack_up_items"]

        with actions_path.open("r", encoding="utf-8") as fin, events_out.open("w", encoding="utf-8") as fout:
            for line in fin:
                if not line.strip():
                    continue
                act = json.loads(line)
                local_id = act["match_id"]
                global_id = local_to_global_id.get(local_id)
                if global_id is None:
                    continue

                player_idx = act["player"]
                raw_type = act.get("action_type", "")
                card_name = act.get("card_name") or None
                attack_name = act.get("attack_name") or ""
                curr_board = parse_board_hash(act.get("board_hash", ""))
                prev_board = prev_board_by_match.get(local_id)

                meta = match_meta[local_id]
                ai_name = meta["agents"][player_idx]
                deck_name = meta["decks"][player_idx]

                # カード使用の記録（1試合内で1回以上使った試合数をカウント）
                if raw_type in USE_ACTION_TYPES and card_name:
                    use_key = (local_id, player_idx, card_name)
                    if use_key not in used_in_match:
                        used_in_match.add(use_key)
                        card_stats_acc["used_games"][(ai_name, deck_name, card_name)] += 1

                    # 攻撃バフアイテム（強い意志など）の追跡
                    if raw_type == "UseItem" and card_name in attack_up_items:
                        temp_atk_bonus[(local_id, player_idx)] += attack_up_items[card_name]

                ev_list = []
                if raw_type == "Attack":
                    opp_idx = 1 - player_idx
                    prev_atk = prev_board.get(player_idx) if prev_board else None
                    prev_def = prev_board.get(opp_idx) if prev_board else None
                    curr_atk = curr_board.get(player_idx)
                    curr_def = curr_board.get(opp_idx)

                    attacker_card = (prev_atk["name"] if prev_atk and prev_atk["name"] else None) or attack_to_monster.get(attack_name)

                    damage = 0
                    if prev_def and prev_def["name"]:
                        defender_ko = (
                            (curr_atk is not None and prev_atk is not None and curr_atk["points"] > prev_atk["points"])
                            or (curr_def is None)
                            or (curr_def["name"] != prev_def["name"])
                        )
                        if not defender_ko and curr_def is not None:
                            damage = max(0, prev_def["hp"] - curr_def["hp"])
                        else:
                            base = attack_base.get((attacker_card, attack_name), attack_fallback.get(attack_name, 0))
                            bonus = temp_atk_bonus.get((local_id, player_idx), 0)
                            damage = max(0, base + bonus - prev_def["shield"])
                    else:
                        damage = attack_base.get((attacker_card, attack_name), attack_fallback.get(attack_name, 0))

                    if attacker_card:
                        ev_list.append({
                            "type": "attack",
                            "card": attacker_card,
                            "damage": damage,
                        })
                        card_stats_acc["total_damage"][(ai_name, deck_name, attacker_card)] += damage

                    # 攻撃でターン終了するため攻撃バフをリセット
                    temp_atk_bonus[(local_id, player_idx)] = 0

                elif raw_type == "EndTurn":
                    temp_atk_bonus[(local_id, player_idx)] = 0

                prev_board_by_match[local_id] = curr_board

                event_obj = {
                    "game_id": global_id,
                    "player": player_idx,
                    "turn": act["turn"],
                    "action": {
                        "type": ACTION_TYPE_MAP.get(raw_type, raw_type),
                        "card": card_name,
                    },
                    "events": ev_list,
                }
                fout.write(json.dumps(event_obj, ensure_ascii=False) + "\n")

    return next_game_id


def report_extreme_card_usage(output_dir, config, card_catalog, card_stats_acc):
    """
    使用率が極端に高い／低いカード（未使用0%含む）を抽出し、
    与ダメージとあわせてターミナル・Markdown・CSVに出力する。
    """
    high_th = float(config.get("card_usage_high_threshold", 0.80))
    low_th = float(config.get("card_usage_low_threshold", 0.20))

    report_dir = Path(output_dir) / "report"
    report_dir.mkdir(parents=True, exist_ok=True)

    all_rows = []
    for (ai_name, deck_name), total_games in sorted(card_stats_acc["deck_games"].items()):
        if total_games <= 0:
            continue
        deck_card_list = card_catalog["deck_cards"].get(deck_name, [])
        for card_name in deck_card_list:
            used_games = card_stats_acc["used_games"].get((ai_name, deck_name, card_name), 0)
            total_dmg = card_stats_acc["total_damage"].get((ai_name, deck_name, card_name), 0)
            usage_rate = used_games / total_games
            avg_dmg_used = (total_dmg / used_games) if used_games > 0 else 0.0
            avg_dmg_all = total_dmg / total_games

            if usage_rate >= high_th:
                status = "高すぎ"
            elif usage_rate <= low_th:
                status = "低すぎ"
            else:
                status = "適正範囲"

            all_rows.append({
                "ai": ai_name,
                "deck": deck_name,
                "card": card_name,
                "kind": card_catalog["card_kind"].get(card_name, ""),
                "status": status,
                "usage_rate": usage_rate,
                "used_games": used_games,
                "total_games": total_games,
                "avg_damage_when_used": avg_dmg_used,
                "avg_damage_per_game": avg_dmg_all,
                "total_damage": total_dmg,
            })

    # 全カード一覧をCSV保存
    all_csv_path = report_dir / "card_usage_all.csv"
    if all_rows:
        with all_csv_path.open("w", encoding="utf-8-sig", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=list(all_rows[0].keys()))
            writer.writeheader()
            writer.writerows(all_rows)

    # 高すぎ・低すぎのみ抽出（AI → 高すぎ優先 → 使用率順）
    extremes = [r for r in all_rows if r["status"] != "適正範囲"]
    extremes.sort(key=lambda r: (r["ai"], 0 if r["status"] == "高すぎ" else 1, -r["usage_rate"] if r["status"] == "高すぎ" else r["usage_rate"], r["deck"], r["card"]))

    # Markdown保存
    md_lines = [
        "# 使用率の偏りが大きいカードと与ダメージ",
        "",
        f"- 抽出基準：使用率 **{high_th:.0%}以上（高すぎ）** または **{low_th:.0%}以下（低すぎ）**（未使用 0% を含む）",
        f"- 対象カード数：{len(extremes)} 件（全 {len(all_rows)} 件中）",
        "",
    ]
    if extremes:
        md_lines.append("| AI | デッキ | カード | 種別 | 判定 | 使用率 | 使用/全試合 | 使用時平均与ダメ | 合計与ダメ |")
        md_lines.append("|---|---|---|---|---|---:|---:|---:|---:|")
        for r in extremes:
            dmg_avg_str = f"{r['avg_damage_when_used']:.1f}" if r["kind"] == "モンスター" else "-"
            dmg_tot_str = f"{r['total_damage']:,}" if r["kind"] == "モンスター" else "-"
            md_lines.append(
                f"| {r['ai']} | {r['deck']} | {r['card']} | {r['kind']} | {r['status']} | "
                f"{r['usage_rate']:.1%} | {r['used_games']}/{r['total_games']} | {dmg_avg_str} | {dmg_tot_str} |"
            )
    else:
        md_lines.append("基準を超える偏りのあるカードはありませんでした。")

    md_path = report_dir / "card_usage_extremes.md"
    md_path.write_text("\n".join(md_lines) + "\n", encoding="utf-8")

    # ターミナル表示
    print(f"\n=== 使用率が高すぎ({high_th:.0%}以上) / 低すぎ({low_th:.0%}以下) のカードと与ダメージ ===")
    if not extremes:
        print("  該当するカードはありませんでした。")
    else:
        header = (
            f"  {pad_left('AI', 6)} | {pad_left('デッキ', 10)} | {pad_left('カード', 14)} | "
            f"{pad_left('判定', 6)} | {pad_right('使用率', 7)} | {pad_right('試合', 7)} | "
            f"{pad_right('平均与ダメ', 10)} | {pad_right('合計与ダメ', 10)}"
        )
        print(header)
        print("  " + "-" * (display_width(header) - 2))
        for r in extremes:
            dmg_avg_str = f"{r['avg_damage_when_used']:.1f}" if r["kind"] == "モンスター" else "-"
            dmg_tot_str = f"{r['total_damage']:,}" if r["kind"] == "モンスター" else "-"
            ratio_str = f"{r['used_games']}/{r['total_games']}"
            print(
                f"  {pad_left(r['ai'], 6)} | {pad_left(r['deck'], 10)} | {pad_left(r['card'], 14)} | "
                f"{pad_left(r['status'], 6)} | {pad_right(f'{r['usage_rate']:.1%}', 7)} | {pad_right(ratio_str, 7)} | "
                f"{pad_right(dmg_avg_str, 10)} | {pad_right(dmg_tot_str, 10)}"
            )

    print(f"\nカード偏りレポート: {md_path}")
    print(f"全カード一覧CSV  : {all_csv_path}")


def run_analysis(output_dir):
    """担当Bの analyze.py で全組み合わせを一括集計・可視化する"""
    print("\n=== 統合判定 (担当B) ===")
    report_out_dir = os.path.join(output_dir, "report")
    args = [
        sys.executable,
        ANALYZE_SCRIPT_PATH,
        output_dir,
        "--out", report_out_dir,
    ]
    subprocess.run(args, check=True, cwd=PROJECT_ROOT)
    print(f"\nレポート: {os.path.join(report_out_dir, 'report.md')}")


def main():
    config_file = os.path.join(EXPERIMENTS_DIR, "config.json")
    config = load_config(config_file)
    card_catalog = load_card_catalog(CARDS_JSON_PATH)

    ais = config.get("ais", [])
    decks = config.get("decks", [])
    matches_per_pair = int(config.get("num_matches_per_pair", 10))
    base_seed = int(config.get("seed", 42))
    parallel = config.get("parallel")

    deck_pairs = list(itertools.combinations(decks, 2))
    if not ais or not deck_pairs:
        print("エラー: config.json に1つ以上の ais と、2つ以上の decks を指定してください。", file=sys.stderr)
        sys.exit(1)

    if not build_cardgame():
        sys.exit(1)

    timestamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    experiment_out_dir = os.path.join(RESULTS_DIR, f"{config['experiment_name']}_{timestamp}")
    save_experiment_metadata(config, timestamp, experiment_out_dir)

    tasks = [(ai, d1, d2) for ai in ais for (d1, d2) in deck_pairs]
    total_tasks = len(tasks)
    next_game_id = 0

    card_stats_acc = {
        "deck_games": defaultdict(int),
        "used_games": defaultdict(int),
        "total_damage": defaultdict(int),
    }

    print(f"=== 総当たり開始: {config['experiment_name']} ({total_tasks}組 × {matches_per_pair}試合) ===")

    for idx, (ai, d1, d2) in enumerate(tasks, start=1):
        pair_tag = f"{ai}_{d1}_vs_{d2}"
        raw_out_dir = os.path.join(experiment_out_dir, "raw", pair_tag)
        pair_seed = base_seed + idx * 10000

        print(f"[{idx}/{total_tasks}] {ai} | {d1} vs {d2}")
        try:
            run_single_pair(ai, d1, d2, matches_per_pair, pair_seed, parallel, raw_out_dir)
            run_log_processor(raw_out_dir, matches_per_pair)
            next_game_id = convert_pair_logs(
                raw_out_dir, experiment_out_dir, pair_tag, next_game_id, card_catalog, card_stats_acc
            )
        except subprocess.CalledProcessError as e:
            print(f"バッチ [{pair_tag}] でエラーが発生しました (終了コード: {e.returncode})", file=sys.stderr)
            sys.exit(1)

    try:
        run_analysis(experiment_out_dir)
        report_extreme_card_usage(experiment_out_dir, config, card_catalog, card_stats_acc)
    except subprocess.CalledProcessError as e:
        print(f"分析スクリプトでエラーが発生しました (終了コード: {e.returncode})", file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()