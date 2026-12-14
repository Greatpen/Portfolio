using System;
using System.Collections.Generic;

namespace CardGame
{
    // ルールベースAIの性格
    public enum AiStyle
    {
        Aggro,  // 攻撃型
        Setup   // 展開型
    }

    // 新ルール対応ルールベースAI
    //
    //  1. 反動負けせず勝てる攻撃があれば攻撃する
    //  2. 進化できるモンスターがいれば進化させる（バトル場優先）
    //  3. 強い意志を使えばこのターン勝てるなら使う
    //  4. エネルギー破壊（相手バトル場のエネを削る）
    //  5. ベンチが空ならたねモンスターを出す（手札の進化先と噛み合う進化元を優遇）
    //  6. 博士（山札に余裕があればドロー）
    //  7. 回復アイテム（大回復・回復薬）
    //  8. 硬い意志（シールド未付与のときに使用）
    //  9. このターン攻撃できるなら攻撃バフ（強い意志・毒の塗り薬）を使う
    // 10. 最も評価が高い技で攻撃（打点・きぜつ・反動きぜつ回避・自己回復・エネ破壊・毒を考慮）
    // 11. 攻撃できない／瀕死でベンチと替えた方が明確に有利なら入れ替え（無料交代を優先、1ターン1回まで）
    // 12. ターン終了
    public class RuleBasedPlayerController : AiPlayerController
    {
        private const int DeckReserve = 4;
        private const int MinHealForSetup = 10;

        private readonly AiStyle style;
        private bool switchedThisTurn = false;

        public override string Name
        {
            get { return style == AiStyle.Aggro ? "aggro" : "setup"; }
        }

        public RuleBasedPlayerController(AiStyle style, Player opponent)
            : base(opponent)
        {
            this.style = style;
        }

        protected override AiMove ChooseMove(Player me, List<AiMove> moves)
        {
            // 1. 反動で相打ち・敗北せず勝てる攻撃があれば即決
            foreach (AiMove move in moves)
            {
                if (move.Type == AiMoveType.Attack && IsCleanWinningAttack(me, move.Attack!))
                {
                    switchedThisTurn = false;
                    return move;
                }
            }

            // 2. 進化できるモンスターがいれば最優先で進化（バトル場の進化元を優先）
            AiMove? evolveMove = null;
            int bestEvolveScore = int.MinValue;

            foreach (AiMove move in moves)
            {
                if (move.Type == AiMoveType.Evolve && move.Card is Monster evo)
                {
                    int score = evo.MaxHP;
                    if (me.ActiveMonster != null && me.ActiveMonster.Name == evo.EvolvesFrom)
                    {
                        score += 1000;
                    }

                    if (score > bestEvolveScore)
                    {
                        bestEvolveScore = score;
                        evolveMove = move;
                    }
                }
            }

            if (evolveMove != null)
            {
                return evolveMove;
            }

            // 3. 「強い意志」を使えばこのターン勝てるなら先に使用
            if (HasUsableAttack(moves))
            {
                foreach (AiMove move in moves)
                {
                    if (move.Type == AiMoveType.UseAttackUp && move.Card is Item atkItem)
                    {
                        if (CanWinWithAttackBonus(me, moves, atkItem.Value))
                        {
                            return move;
                        }
                    }
                }
            }

            // 4. エネルギー破壊：相手バトル場にエネルギーがあるなら妨害
            foreach (AiMove move in moves)
            {
                if (move.Type == AiMoveType.UseDestroyEnergy)
                {
                    return move;
                }
            }

            // 5. ベンチにたねモンスターを出す
            AiMove? benchMove = null;
            int bestBenchScore = int.MinValue;

            foreach (AiMove move in moves)
            {
                if (move.Type == AiMoveType.PlayMonster && move.Card is Monster m)
                {
                    int score = GetPreference(me, m);
                    if (score > bestBenchScore)
                    {
                        bestBenchScore = score;
                        benchMove = move;
                    }
                }
            }

            if (benchMove != null)
            {
                return benchMove;
            }

            // 6. 博士（ドロー）
            foreach (AiMove move in moves)
            {
                if (move.Type == AiMoveType.UseDraw && ShouldDraw(me, (Item)move.Card!))
                {
                    return move;
                }
            }

            // 7. 回復アイテム（回復量が一番多いもの）
            AiMove? healMove = null;

            foreach (AiMove move in moves)
            {
                if (move.Type == AiMoveType.UseHeal && ShouldHeal(me, move))
                {
                    if (healMove == null || GetHealAmount(move) > GetHealAmount(healMove))
                    {
                        healMove = move;
                    }
                }
            }

            if (healMove != null)
            {
                return healMove;
            }

            // 8. 硬い意志（まだシールドが付いておらず、相手から攻撃されそうな場合）
            if (me.ActiveMonster != null && me.ActiveMonster.TemporaryDamageShield == 0)
            {
                foreach (AiMove move in moves)
                {
                    if (move.Type == AiMoveType.UseDefenceUp)
                    {
                        return move;
                    }
                }
            }

            // 9. 攻撃できるターンなら「強い意志」「毒の塗り薬」を攻撃前に使う
            if (HasUsableAttack(moves) && me.ActiveMonster != null && opponent.ActiveMonster != null)
            {
                foreach (AiMove move in moves)
                {
                    if (move.Type == AiMoveType.UseAttackUp)
                    {
                        return move;
                    }
                }

                if (!opponent.ActiveMonster.IsPoisoned && !me.ActiveMonster.HasPoisonNextAttack)
                {
                    foreach (AiMove move in moves)
                    {
                        if (move.Type == AiMoveType.UsePoison)
                        {
                            return move;
                        }
                    }
                }
            }

            // 10. 最も評価の高い技で攻撃
            AiMove? bestAttack = null;
            int bestAttackScore = int.MinValue;

            foreach (AiMove move in moves)
            {
                if (move.Type == AiMoveType.Attack)
                {
                    int score = ScoreAttack(me, move.Attack!);
                    if (score > bestAttackScore)
                    {
                        bestAttackScore = score;
                        bestAttack = move;
                    }
                }
            }

            // 反動で確実に負ける技しかなく、交代で逃げられる場合は交代を優先
            if (bestAttack != null && (!CausesImmediateSelfLoss(me, bestAttack.Attack!) || switchedThisTurn))
            {
                switchedThisTurn = false;
                return bestAttack;
            }

            // 11. 入れ替え判断（1ターン1回まで・無料交代を優先）
            if (!switchedThisTurn && ShouldSwitch(me, bestAttack == null))
            {
                foreach (AiMove move in moves)
                {
                    if (move.Type == AiMoveType.UseFreeRetreat)
                    {
                        switchedThisTurn = true;
                        return move;
                    }
                }

                // 通常入れ替えはエネルギー1消費するため、ベンチがすぐ攻撃できるか瀕死退避のときだけ
                if (me.BenchMonster != null && me.BenchMonster.EnergyCount >= 1)
                {
                    foreach (AiMove move in moves)
                    {
                        if (move.Type == AiMoveType.SwitchMonster)
                        {
                            switchedThisTurn = true;
                            return move;
                        }
                    }
                }
            }

            // 交代できなかった場合は残っている攻撃があれば撃つ
            if (bestAttack != null)
            {
                switchedThisTurn = false;
                return bestAttack;
            }

            // 12. ターン終了
            switchedThisTurn = false;
            return new AiMove(AiMoveType.EndTurn);
        }

        protected override Monster ChooseFirstMonster(Player me, List<Monster> monsters)
        {
            Monster best = monsters[0];

            foreach (Monster monster in monsters)
            {
                if (GetPreference(me, monster) > GetPreference(me, best))
                {
                    best = monster;
                }
            }

            return best;
        }

        private bool HasUsableAttack(List<AiMove> moves)
        {
            foreach (AiMove move in moves)
            {
                if (move.Type == AiMoveType.Attack)
                {
                    return true;
                }
            }
            return false;
        }

        private bool CanWinWithAttackBonus(Player me, List<AiMove> moves, int bonus)
        {
            foreach (AiMove move in moves)
            {
                if (move.Type == AiMoveType.Attack && IsCleanWinningAttack(me, move.Attack!, bonus))
                {
                    return true;
                }
            }
            return false;
        }

        // 反動で相打ち・敗北にならず勝ちが確定する攻撃か
        private bool IsCleanWinningAttack(Player me, Attack attack, int extraAttackBonus = 0)
        {
            Monster? active = me.ActiveMonster;
            Monster? target = opponent.ActiveMonster;

            if (active == null || target == null)
            {
                return false;
            }

            int damage = AiHelper.GetEffectiveDamage(attack, active, target, extraAttackBonus);
            bool knockOut = damage >= target.CurrentHP;
            bool meWins = knockOut && (me.Points + 1 >= AiHelper.PointsToWin || opponent.BenchMonster == null);

            if (!meWins)
            {
                return false;
            }

            int recoil = AiHelper.GetRecoilDamage(attack);
            bool selfKo = recoil >= active.CurrentHP;
            bool oppAlsoWins = selfKo && (opponent.Points + 1 >= AiHelper.PointsToWin || me.BenchMonster == null);

            return !oppAlsoWins;
        }

        // 反動できぜつして相手が勝利条件を満たしてしまうか
        private bool CausesImmediateSelfLoss(Player me, Attack attack)
        {
            Monster? active = me.ActiveMonster;
            if (active == null) return false;

            int recoil = AiHelper.GetRecoilDamage(attack);
            if (recoil < active.CurrentHP) return false;

            return opponent.Points + 1 >= AiHelper.PointsToWin || me.BenchMonster == null;
        }

        // 攻撃技の評価値
        private int ScoreAttack(Player me, Attack attack)
        {
            Monster? active = me.ActiveMonster;
            Monster? target = opponent.ActiveMonster;

            if (active == null || target == null)
            {
                return AiHelper.GetTotalDamage(attack);
            }

            int damage = AiHelper.GetEffectiveDamage(attack, active, target);
            int score = damage;

            // 相手を倒せるなら大きく加点
            if (damage >= target.CurrentHP)
            {
                score += 120;
            }

            // 自己回復の評価
            int healSelf = Math.Min(AiHelper.GetHealSelfAmount(attack), active.MaxHP - active.CurrentHP);
            score += healSelf / 2;

            // エネルギー破壊の評価
            if (AiHelper.HasEffect(attack, EffectType.DestroyEnergy) && target.EnergyCount > 0 && damage < target.CurrentHP)
            {
                score += 25;
            }

            // 毒付与の評価
            if (AiHelper.HasEffect(attack, EffectType.Poison) && !target.IsPoisoned && damage < target.CurrentHP)
            {
                score += 15;
            }

            // 反動ダメージの減点
            int recoil = AiHelper.GetRecoilDamage(attack);
            if (recoil > 0)
            {
                score -= recoil / 2;
                if (recoil >= active.CurrentHP)
                {
                    score -= CausesImmediateSelfLoss(me, attack) ? 500 : 80;
                }
            }

            return score;
        }

        // ベンチと入れ替えるべきか
        private bool ShouldSwitch(Player me, bool cannotAttack)
        {
            Monster? active = me.ActiveMonster;
            Monster? bench = me.BenchMonster;

            if (active == null || bench == null || bench.IsDefeated())
            {
                return false;
            }

            // 攻撃できない状態で、ベンチなら攻撃できる
            if (cannotAttack && AiHelper.GetMaxDamage(bench, bench.EnergyCount) > 0)
            {
                return true;
            }

            // バトル場が瀕死かつベンチのHPが十分高い
            if (active.CurrentHP <= 30 && bench.CurrentHP >= active.CurrentHP + 40)
            {
                return true;
            }

            return false;
        }

        private bool ShouldDraw(Player me, Item item)
        {
            if (me.Deck.Count - item.Value < DeckReserve)
            {
                return false;
            }

            if (style == AiStyle.Aggro)
            {
                return true;
            }

            bool hasBasicInHand = false;

            foreach (Card card in me.Hand)
            {
                if (AiHelper.IsBasicMonster(card))
                {
                    hasBasicInHand = true;
                    break;
                }
            }

            return me.BenchMonster == null && !hasBasicInHand;
        }

        private bool ShouldHeal(Player me, AiMove move)
        {
            int healAmount = GetHealAmount(move);

            if (healAmount <= 0)
            {
                return false;
            }

            if (SavesFromKnockOut(me, move.HealTarget!, healAmount))
            {
                return true;
            }

            return style == AiStyle.Setup && healAmount >= MinHealForSetup;
        }

        private bool SavesFromKnockOut(Player me, Monster target, int healAmount)
        {
            Monster? active = me.ActiveMonster;
            Monster? opponentActive = opponent.ActiveMonster;

            if (target != active || active == null || opponentActive == null)
            {
                return false;
            }

            if (AiHelper.GetMaxDamage(active, active.EnergyCount) >= opponentActive.CurrentHP)
            {
                return false;
            }

            int threat = Math.Max(0, AiHelper.GetNextTurnDamage(opponentActive) - active.TemporaryDamageShield);

            return threat >= target.CurrentHP && threat < target.CurrentHP + healAmount;
        }

        private int GetHealAmount(AiMove move)
        {
            Item item = (Item)move.Card!;
            Monster target = move.HealTarget!;

            return Math.Min(item.Value, target.MaxHP - target.CurrentHP);
        }

        // モンスターの好み（手札に進化先がある進化元はボーナス加点）
        private int GetPreference(Player me, Monster monster)
        {
            int score = (style == AiStyle.Aggro)
                ? AiHelper.GetMaxDamage(monster, 2)
                : monster.MaxHP;

            foreach (Card card in me.Hand)
            {
                if (card is Monster evo && evo.EvolvesFrom == monster.Name)
                {
                    score += 30;
                    break;
                }
            }

            return score;
        }
    }
}