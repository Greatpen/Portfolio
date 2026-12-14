# ゲームプログラマー ポートフォリオ（鈴木 祐太）

リアルタイム3Dアクションの **C++ 設計・制御（UE5）** と、不完全情報ゲームにおける **探索AI・大規模自動バランス検証基盤（C# / Python）** の2作品をまとめたポートフォリオ用リポジトリです。

## 収録作品一覧

| No. | 作品名 | 制作形態 | 使用技術 | 技術的な見どころ | 詳細へ |
| :---: | :--- | :---: | :--- | :--- | :---: |
| **①** | **FirstGame**（3Dボスアクションゲーム） | 個人制作 | C++ / UE5.7 / Blueprint | 排他的ステートマシン、先行入力、7方向退避ボスAI、弱参照ロックオン | [詳細を見る](#project1) |
| **②** | **デジタルカードゲーム 探索AI ＆ 自動検証基盤** | 5名チーム | C# (.NET 10) / Python 3.13 | 決定化MCTS、新ルール適応ルールベースAI、60,000試合の自動対戦・ログ分析パイプライン、バグ解析改修 | [詳細を見る](#project2) |

---

<a id="project1"></a>
## 作品①：FirstGame - 3D ボスアクションゲーム（UE5 / C++）

Unreal Engine 5（C++ / Behavior Tree / Blueprint）で制作した、1対1のボス戦に特化した3Dアクションゲームです。  
「**操作レスポンスの心地よさ**」と「**破綻しないボスAI設計**」をテーマに、プレイヤーの状態管理・先行入力・ロックオン制御、およびボスAIの空間認識・多方向退避探索を C++ で実装しました。

### プレイ動画・実行ファイル（Windows）

* **実行ビルド（Google ドライブ）**: https://drive.google.com/drive/folders/1C10R5abAN5gnyDGAZuIhwhL6OTq2D6Jb?usp=drive_link
  * ※ 実行ビルドは `FirstGame.exe` 単体ではなく、**フォルダ全体をダウンロード**したうえで `FirstGame.exe` を実行してください。
* **プレイ動画** :https://youtu.be/sx0TL2tfe3E
### 開発概要

| 項目 | 内容 |
| :--- | :--- |
| **制作形態** | 個人制作 |
| **制作期間** | 2026年10月 〜 2026年12月 |
| **開発環境** | Unreal Engine 5.7 / Visual Studio / C++ / Blueprint |
| **対応OS** | Windows 10 / 11 (64-bit) |

> **公開範囲について**  
> `FirstGame/` には自作の C++ ソースコードおよび設定ファイルのみを公開しています。キャラクターモデル・アニメーション等のバイナリアセット（`Content/`）は、外部無料アセット（Paragon シリーズ等）のライセンス規約およびファイルサイズ制限のため除外しています。

### 操作方法（キーボード＆マウス）

| 操作 | キー |
| :--- | :--- |
| 移動 | `W` `A` `S` `D` |
| 視点操作 | マウス移動 |
| 攻撃（3段コンボ） | 左クリック |
| 回避（無敵時間あり） | `Shift` |
| ロックオン切替 | `Q` |
| ポーズメニュー | `Esc` |

### 技術的なアピールポイント・主要ソースコード

採用担当者・エンジニアの方に見ていただきたい自作 C++ ファイル一覧です。

| 機能 | クラス / ファイル | 技術ポイント |
| :--- | :--- | :--- |
| **プレイヤー制御・ロックオン** | [`MyPlayerCharacter.h`](FirstGame/Source/FirstGame/MyPlayerCharacter.h) / [`.cpp`](FirstGame/Source/FirstGame/MyPlayerCharacter.cpp) | 排他的ステートマシン、時刻ベースの先行入力、弱参照と視線チェックを用いたターゲットロックオン |
| **ボスAI：空間認識サービス** | [`BTService_UpdateTargetInfo.h`](FirstGame/Source/FirstGame/BTService_UpdateTargetInfo.h) / [`.cpp`](FirstGame/Source/FirstGame/BTService_UpdateTargetInfo.cpp) | 水平距離算出、内積・外積（`atan2`）による符号付き相対角度と背後判定 |
| **ボスAI：壁際回避タスク** | [`BTTask_FindRetreatPoint.h`](FirstGame/Source/FirstGame/BTTask_FindRetreatPoint.h) / [`.cpp`](FirstGame/Source/FirstGame/BTTask_FindRetreatPoint.cpp) | 7方向サンプリング、NavMesh投影＋レイキャスト、評価関数による最適退避先選定 |

#### 1. 排他的ステートマシンと時刻ベースの先行入力（`AMyPlayerCharacter`）
* **状態の不整合防止**: 複数の `bool` フラグ管理で発生しやすい「回避キャンセル時の摩擦戻し忘れ」などのバグを構造的に防ぐため、`EPlayerActionState`（`Idle` / `Attacking` / `Evading` / `Dead`）を導入し、`ChangeActionState()` で Enter / Exit 処理を一元管理しました。
* **入力レスポンスの向上**: 攻撃硬直や回避無敵中に押された入力を `InputBufferDuration`（0.2秒）保持し、`EnableComboWindow()` や `ResetCombatState()` のタイミングで即座に消費・発動する先行入力（Input Buffering）を実装しました。

#### 2. C++ × Behavior Tree のハイブリッドボスAI設計
実務での運用を意識し、**計算負荷や保守性が問われる数学処理・探索ロジックを C++ に分離**しつつ、距離閾値・角度・評価重みは `UPROPERTY(EditAnywhere)` で公開して Behavior Tree 上から即座に調整できる設計にしました。

* **空間認識（`UBTService_UpdateTargetInfo`）**:
  * ボスとプレイヤーの身長差によるズレを防ぐため水平面（2D）で距離と方向を算出。
  * 前方ベクトルとターゲット方向ベクトルの内積・外積（`atan2`）から符号付き相対角度（`-180° 〜 180°`）を求め、背後への張り付きを検知して離脱行動へ分岐させています。
* **壁際スタックを防ぐ多方向退避探索（`UBTTask_FindRetreatPoint`）**:
  * プレイヤーの反対方向を基準に7方向（`0°, ±30°, ±60°, ±90°`）の候補点を生成。
  * `ProjectPointToNavigation` による NavMesh 投影と `NavigationRaycast` による壁判定を行い、「ターゲットからの距離」「確保できた移動距離」「真後ろ方向との一致度」の重み付きスコアで最適な退避地点を選定しています。

#### 3. 安全な参照管理とカメラ制御によるターゲットロックオン（`AMyPlayerCharacter`）
* **ダングリングポインタ対策**: ロックオン対象を `TWeakObjectPtr<AActor>` で保持し、撃破・破棄時の不正参照を防止しています。
* **対象選定とカメラ補間**: 距離・カメラ正面との内積・`LineTraceSingleByChannel` による遮蔽物チェックで対象を選定。`FMath::RInterpTo` による追従と Pitch クランプ（上限 `-5.0f`）で、大型ボス密着時のカメラ地面潜り込みを防いでいます。

### 使用アセット・権利表記

* キャラクターモデル・アニメーション・背景・BGM：Epic Games 社提供「Paragon」シリーズ等の公式無料アセット
* SE：効果音ラボ、Springin

---

<a id="project2"></a>
## 作品②：デジタルカードゲーム向け探索AI ＆ 自動バランス検証パイプライン（C# / Python）

5名チームで開発した C# 製デジタルカードゲームにおいて、私が主担当を務めた **探索AI（決定化MCTS）** および **複数AI・複数デッキの自動対戦〜分析パイプライン** の抜粋コードです。

> **ご注意（抜粋公開について）**  
> チーム開発における他メンバー担当分（ゲームエンジン本体・一部ログ分析ツール）を除き、自身が主担当として実装したコードのみを掲載しているため、本リポジトリ単体でのビルド・実行はできません。  
> 実際の稼働結果として、本パイプラインで **計60,000試合（6組 × 10,000試合）** を検証した出力グラフ・分析レポートを `CardGame_AI/docs/samples/` に掲載しています。

### 開発概要と担当範囲

| 項目 | 内容 |
| :--- | :--- |
| **開発体制** | 5名チーム開発（ゲーム本体／ルールベースAI／自動対戦基盤／統計分析／探索AI・実験パイプライン） |
| **使用技術** | C# (.NET 10) / Python 3.13 / Git / GitHub |
- **主な担当領域:**
  1. **決定化モンテカルロ木探索（MCTS）AIおよび盤面評価関数の実装**（`src/AI/MctsController.cs`, `BoardEvaluator.cs`）
  2. **ルールベースAIの設計・新ルール適応**（`src/AI/RuleBasedPlayerController.cs`, `AiPlayerController.cs`, `AiMove.cs`, `AiHelper.cs`）
  3. **1コマンド自動対戦・ログ変換・偏り分析パイプラインの構築**（`src/experiments/run_experiment.py`, `config.json`）
  4. **ゲーム仕様変更に伴う自動対戦基盤のバグ解析・改修**
### 主要ソースコード（担当箇所）

| 機能 | ファイル | 技術ポイント |
| :--- | :--- | :--- |
| **決定化MCTS探索AI** | [`MctsController.cs`](CardGame_AI/src/AI/MctsController.cs) | 非公開領域の決定化サンプリング、UCB1木探索、深さ上限（`MaxPlayoutDepth`）制御 |
| **盤面評価関数** | [`BoardEvaluator.cs`](CardGame_AI/src/AI/BoardEvaluator.cs) | 深さ制限プレイアウト終端における盤面優劣の定量評価 |
| **自動対戦・分析パイプライン** | [`run_experiment.py`](CardGame_AI/src/experiments/run_experiment.py) / [`config.json`](CardGame_AI/src/experiments/config.json) | 並列総当たり実行、ログ統合・スキーマ変換、実与ダメージ復元、使用率の偏り自動抽出 |

### 大規模検証結果（計60,000試合：各組み合わせ10,000試合）

`run_experiment.py` の1コマンド実行により、2種類のAI（`rule` / `mcts`）× 3デッキ総当たりの自動対戦・異常検知・統計可視化・カード使用率の偏り抽出までを一気通貫で実施しました。

#### デッキ別総合勝率と判定

| デッキ | ルールベースAI (`rule`) | 決定化MCTS (`mcts`) | 総合判定 |
| :--- | :---: | :---: | :--- |
| **火のデッキ** | 51.6%（適正） | **58.1%（強すぎ）** | 一部のAIでのみ外れ値 |
| **草のデッキ** | 50.4%（適正） | 50.0%（適正） | 適正 |
| **水のデッキ** | 48.0%（適正） | **41.9%（弱すぎ）** | 一部のAIでのみ外れ値 |

#### 出力グラフ・詳細レポート

| デッキ勝率（95%信頼区間） | 相性ヒートマップ（MCTS） | 相性ヒートマップ（Rule） |
| :---: | :---: | :---: |
| ![デッキ勝率](CardGame_AI/docs/samples/deck_winrate.png) | ![相性表MCTS](CardGame_AI/docs/samples/matchup_mcts.png) | ![相性表Rule](CardGame_AI/docs/samples/matchup_rule.png) |

* 統計分析レポート全文：[CardGame_AI/docs/samples/report.md](CardGame_AI/docs/samples/report.md)
* カード使用率の偏り・与ダメージ集計レポート：[CardGame_AI/docs/samples/card_usage_extremes.md](CardGame_AI/docs/samples/card_usage_extremes.md)

#### 検証データから得られたバランス上の発見
1. **複数AI比較による潜在的バランス偏りの可視化**  
   ルールベースAI単体では3デッキとも 48.0%〜51.6% の適正範囲に収まっていましたが、探索AI（MCTS）を導入して比較したことで、**火のデッキ（58.1%）の優位性と水のデッキ（41.9%）の劣勢**という潜在的な格差を検出できました。
2. **与ダメージ集計による勝率偏りの要因特定**  
   カード別与ダメージ復元機能により、MCTS環境では火のデッキの「サラマンダー」が使用率 81.4%・使用時平均与ダメージ **21.7**（草の「ファルコン」11.2、水の「ゲッソー」10.3 の約2倍）と突出していることが判明し、具体的なパラメータ調整対象を定量的に特定できました。
3. **AIの行動傾向と改善課題の定量検知**  
   ルールベースAIでは全 30,000 試合で異常フラグ 0 件（10,000 試合あたり約 6 秒で完走）を達成しつつ、アイテム「無料交代」の使用率が 0.5%〜9.5% と極端に低い傾向を確認しました。また、MCTS側では全 30,000 試合で未決着・盤面ループを 0 件に抑えつつ、膠着（ロック）の発生を検知できたため、評価関数の攻撃志向バランス改善という次の課題も明確化できました。

### 工夫した点・解決した技術課題

#### 1. 不完全情報ゲームに対する決定化MCTSの設計・実装
相手の手札と山札が非公開となるカードゲームの特性に対し、シミュレーションごとに非公開領域をシャッフルして再配分する **決定化（Determinization）** と **UCB1** による木探索を組み合わせました。  
探索木の選択フェーズおよびプレイアウト双方に深さ上限（`MaxPlayoutDepth`）を設けることで、循環盤面でのフリーズを防ぎつつ数万試合規模の自動検証に耐えうる処理安定性を確保しました。

#### 2. 他メンバーのツールを無改変で繋ぐ1コマンド実験パイプライン
チーム内で C# 対戦ランナーと Python 分析ツールのログ仕様（スキーマ・ファイル分割形式・ID体系）が異なっていたため、既存ツールへの変更競合を避けつつ以下を自動連携するブリッジ兼パイプラインを構築しました。

1. `dotnet build` の事前1回実行と `--no-build`・並列実行による高速な総当たり対戦
2. シード値・デッキ・AI・使用率閾値の外部設定化（`config.json`）と `Cards.json` のハッシュ記録による実験再現性の担保
3. 試合ログ・行動ログの通しID再採番とスキーマ変換、Windows環境での文字コード（UTF-8 / CP932）自動判別
4. 盤面ハッシュ（`board_hash`）の攻撃前後差分と一時バフ・シールド状態からの **実与ダメージ復元**
5. 未使用（0%）を含む「使用率が極端に高い／低いカード」の自動抽出と、Markdown・CSV・コンソール整形出力

### 3. 仕様変更（進化・新アイテム・入れ替え・反動ダメージ）へのAI・基盤の迅速な適応
開発中盤のゲーム本体アップデートで、進化ルール（`EvolvesFrom`）・新アイテム・モンスター入れ替え・反動ダメージが導入された際、既存AIおよび自動対戦基盤の双方へ追従改修を行いました。

- **ルールベースAI（`RuleBasedPlayerController` 系）の戦術拡張:**  
  たねモンスター配置と進化（`Evolve`）の優先度判定、新アイテムおよび入れ替えの効果的な使用条件に加え、**反動ダメージで自軍モンスターがきぜつ（自滅）するリスクを考慮した攻撃判断**を `AiHelper` / `AiMove` を含めて実装しました。
- **自動対戦基盤（`Runner` 系）のバグ解析と根本解決:**  
  仕様変更直後に発生した「2000手空振り未決着・盤面ループ（MCTSで50%発生）・1ターン目即敗北」を行動ログとリプレイから解析。合法手生成の進化対応・新アイテム処理・反動による攻撃側きぜつ判定を改修し、**60,000試合規模の検証で未決着0件・盤面ループ0件**まで安定化させました。

---

## リポジトリ構成

```text
Portfolio/
├── README.md
├── FirstGame/                                      # 作品①：UE5 3Dボスアクション（C++）
│   ├── Config/
│   ├── Source/
│   │   └── FirstGame/
│   │       ├── MyPlayerCharacter.h / .cpp          # 状態管理・先行入力・ロックオン
│   │       ├── BTService_UpdateTargetInfo.h / .cpp # 空間認識・背後判定サービス
│   │       └── BTTask_FindRetreatPoint.h / .cpp    # 7方向退避探索タスク
│   └── FirstGame.uproject
└── CardGame_AI/                                    # 作品②：カードゲームAI ＆ 自動検証基盤
    ├── src/
    │   ├── AI/
    │   │   ├── MctsController.cs                   # 決定化MCTSコントローラー（主担当）
    │   │   └── BoardEvaluator.cs                   # 盤面評価関数（主担当）
    ├── RuleBasedPlayerController.cs  # ルールベースAI（aggro/setup・新ルール対応）
    │   │   ├── AiPlayerController.cs         # AIコントローラー共通制御
    │   │   ├── AiMove.cs                     # 行動表現（進化・アイテム・入れ替え含む）
    │   │   └── AiHelper.cs                   # 盤面判定・反動きぜつ計算ヘルパー
    │   └── experiments/
    │       ├── run_experiment.py                   # 自動対戦・ログ変換・偏り分析パイプライン
    │       └── config.json                         # 実験設定ファイル
    └── docs/
        └── samples/
            ├── deck_winrate.png                    # デッキ勝率グラフ（60,000試合）
            ├── matchup_mcts.png                    # 相性ヒートマップ（MCTS）
            ├── matchup_rule.png                    # 相性ヒートマップ（Rule）
            ├── report.md                           # 統計分析レポート
            └── card_usage_extremes.md              # カード使用率偏り・与ダメージ表
