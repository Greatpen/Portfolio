\# FirstGame - 3D ボスアクションゲーム（UE5 / C++）



Unreal Engine 5（C++ / Behavior Tree / Blueprint）で制作した、1対1のボス戦に特化した3Dアクションゲームです。  

\*\*「操作レスポンスの心地よさ」\*\*と\*\*「破綻しないボスAI設計」\*\*をテーマに、プレイヤーの状態管理・先行入力・ロックオン制御、およびボスAIの空間認識・多方向退避探索を C++ で実装しました。



\## プレイ動画・実行ファイル（Windows）



\* \*\*プレイ動画・実行ビルド（Google ドライブ）\*\*: https://drive.google.com/drive/folders/1C10R5abAN5gnyDGAZuIhwhL6OTq2D6Jb?usp=drive\_link

&#x20; \* ※ 実行ビルドは `FirstGame.exe` 単体ではなく、\*\*フォルダ全体をダウンロード\*\*したうえで `FirstGame.exe` を実行してください。



\## 開発概要



| 項目 | 内容 |

| :--- | :--- |

| \*\*制作形態\*\* | 個人制作 |

| \*\*制作期間\*\* | 2026年10月 〜 2026年12月 |

| \*\*開発環境\*\* | Unreal Engine 5.7 / Visual Studio / C++ / Blueprint |

| \*\*対応OS\*\* | Windows 10 / 11 (64-bit) |



> \*\*リポジトリの構成について\*\*  

> 本リポジトリには自作の C++ ソースコードおよび設定ファイルのみを公開しています。キャラクターモデル・アニメーション等のバイナリアセット（`Content/`）は、外部無料アセット（Paragon シリーズ等）のライセンス規約およびファイルサイズ制限のため除外しています。



\---



\## 操作方法（キーボード＆マウス）



| 操作 | キー |

| :--- | :--- |

| 移動 | `W` `A` `S` `D` |

| 視点操作 | マウス移動 |

| 攻撃（3段コンボ） | 左クリック |

| 回避（無敵時間あり） | ` Shift ` |

| ロックオン切替 | ` Q` |

| ポーズメニュー | `Esc` |



\---



\## 技術的なアピールポイント・主要ソースコード



採用担当者・エンジニアの方に見ていただきたい自作 C++ ファイル一覧です。



| 機能 | クラス / ファイル | 技術ポイント |

| :--- | :--- | :--- |

| \*\*プレイヤー制御・ロックオン\*\* | \[`MyPlayerCharacter.h`](Source/FirstGame/MyPlayerCharacter.h) / \[`.cpp`](Source/FirstGame/MyPlayerCharacter.cpp) | 排他的ステートマシン、時刻ベースの先行入力、弱参照と視線チェックを用いたターゲットロックオン |

| \*\*ボスAI：空間認識サービス\*\* | \[`BTService\_UpdateTargetInfo.h`](Source/FirstGame/BTService\_UpdateTargetInfo.h) / \[`.cpp`](Source/FirstGame/BTService\_UpdateTargetInfo.cpp) | 水平距離算出、内積・外積（`atan2`）による符号付き相対角度と背後判定 |

| \*\*ボスAI：壁際回避タスク\*\* | \[`BTTask\_FindRetreatPoint.h`](Source/FirstGame/BTTask\_FindRetreatPoint.h) / \[`.cpp`](Source/FirstGame/BTTask\_FindRetreatPoint.cpp) | 7方向サンプリング、NavMesh投影＋レイキャスト、評価関数による最適退避先選定 |



\### 1. 排他的ステートマシンと時刻ベースの先行入力（`AMyPlayerCharacter`）

\* \*\*状態の不整合防止\*\*: 複数の `bool` フラグ管理で発生しやすい「回避キャンセル時の摩擦戻し忘れ」などのバグを構造的に防ぐため、`EPlayerActionState`（`Idle` / `Attacking` / `Evading` / `Dead`）を導入し、`ChangeActionState()` で Enter / Exit 処理を一元管理しました。

\* \*\*入力レスポンスの向上\*\*: 攻撃硬直や回避無敵中に押された入力を `InputBufferDuration`（0.2秒）保持し、`EnableComboWindow()` や `ResetCombatState()` のタイミングで即座に消費・発動する先行入力（Input Buffering）を実装しました。



\### 2. C++ × Behavior Tree のハイブリッドボスAI設計

実務での運用を意識し、\*\*計算負荷や保守性が問われる数学処理・探索ロジックを C++ に分離\*\*しつつ、距離閾値・角度・評価重みは `UPROPERTY(EditAnywhere)` で公開して Behavior Tree 上から即座に調整できる設計にしました。



\* \*\*空間認識（`UBTService\_UpdateTargetInfo`）\*\*:

&#x20; \* ボスとプレイヤーの身長差によるズレを防ぐため水平面（2D）で距離と方向を算出。

&#x20; \* 前方ベクトルとターゲット方向ベクトルの内積・外積（`atan2`）から符号付き相対角度（$-180^\\circ \\sim 180^\\circ$）を求め、背後への張り付きを検知して離脱行動へ分岐させています。

\* \*\*壁際スタックを防ぐ多方向退避探索（`UBTTask\_FindRetreatPoint`）\*\*:

&#x20; \* プレイヤーの反対方向を基準に7方向（$0^\\circ, \\pm 30^\\circ, \\pm 60^\\circ, \\pm 90^\\circ$）の候補点を生成。

&#x20; \* `ProjectPointToNavigation` による NavMesh 投影と `NavigationRaycast` による壁判定を行い、「ターゲットからの距離」「確保できた移動距離」「真後ろ方向との一致度」の重み付きスコアで最適な退避地点を選定しています。



\### 3. 安全な参照管理とカメラ制御によるターゲットロックオン（`AMyPlayerCharacter`）

\* \*\*ダングリングポインタ対策\*\*: ロックオン対象を `TWeakObjectPtr<AActor>` で保持し、撃破・破棄時の不正参照を防止しています。

\* \*\*対象選定とカメラ補間\*\*: 距離・カメラ正面との内積・`LineTraceSingleByChannel` による遮蔽物チェックで対象を選定。`FMath::RInterpTo` による追従と Pitch クランプ（上限 `-5.0f`）で、大型ボス密着時のカメラ地面潜り込みを防いでいます。



\---



\## 使用アセット・権利表記



\* キャラクターモデル・アニメーション・背景・BGM：Epic Games 社提供「Paragon」シリーズ等の公式無料アセット

\* SE：効果音ラボ、Springin



\## 制作者



\* \*\*氏名\*\*: 鈴木 祐太

