using System;
using System.Collections.Generic;
using System.Linq;
using CardGame;
using CardGame.Runner;

namespace CardGame.AI
{
    /// <summary>
    /// MCTSの探索木を構成するノード
    /// </summary>
    public class MctsNode
    {
        public GameState State { get; }
        public MctsNode? Parent { get; }
        public GameAction? ActionToReach { get; }
        public List<MctsNode> Children { get; } = new List<MctsNode>();
        public int VisitCount { get; set; } = 0;
        public double WinCount { get; set; } = 0.0;
        public List<GameAction> UntriedActions { get; }

        public MctsNode(GameState state, MctsNode? parent, GameAction? action, List<GameAction> untriedActions)
        {
            State = state;
            Parent = parent;
            ActionToReach = action;
            UntriedActions = untriedActions;
        }

        /// <summary>
        /// UCB1（Upper Confidence Bound 1）スコアを算出する
        /// </summary>
        public double GetUcb1Score(double explorationParameter = 1.414)
        {
            if (VisitCount == 0) return double.MaxValue;
            double exploit = WinCount / VisitCount;
            double explore = Math.Sqrt(Math.Log(Parent!.VisitCount) / VisitCount);
            return exploit + explorationParameter * explore;
        }
    }

    /// <summary>
    /// 不完全情報カードゲーム向けの決定化モンテカルロ木探索（Determinized MCTS）コントローラー
    /// </summary>
    public class MctsController
    {
        // 自動対戦での検証速度と探索精度のバランスを取るためのシミュレーション回数
        private const int MaxSimulations = 100;
        private readonly Random random = Random.Shared;

        // 探索木・プレイアウトが循環状態に陥るのを防ぐ最大深さ制限
        private const int MaxPlayoutDepth = 50;

        /// <summary>
        /// 現在の盤面から決定化MCTSを実行し、最も訪問回数の多い合法手を返す
        /// </summary>
        public GameAction ChooseAction(GameState currentState, int myPlayerIndex)
        {
            GameState rootState = currentState.Clone();
            var legalActions = rootState.GetLegalActions().ToList();
            var rootNode = new MctsNode(rootState, null, null, legalActions);

            for (int i = 0; i < MaxSimulations; i++)
            {
                MctsNode node = rootNode;

                // 非公開領域（相手の手札・山札）をランダムに再配分する決定化を実行
                GameState simState = rootState.Determinize(myPlayerIndex, random);

                // 1. Selection（UCB1に基づく子ノード選択・深度上限付き）
                int treeDepth = 0;
                while (node.UntriedActions.Count == 0 && node.Children.Count > 0 && treeDepth < MaxPlayoutDepth)
                {
                    node = node.Children.OrderByDescending(c => c.GetUcb1Score()).First();
                    simState = node.State.Clone();
                    treeDepth++;
                }

                // 2. Expansion（未探索アクションを1手展開）
                if (node.UntriedActions.Count > 0)
                {
                    GameAction actionToTry = node.UntriedActions[random.Next(node.UntriedActions.Count)];
                    node.UntriedActions.Remove(actionToTry);

                    simState.ApplyAction(actionToTry);

                    var nextLegalActions = simState.GetLegalActions().ToList();
                    var childNode = new MctsNode(simState, node, actionToTry, nextLegalActions);
                    node.Children.Add(childNode);
                    node = childNode;
                }

                // 3. Simulation（深さ制限付きランダムプレイアウト＋盤面評価）
                double score = RunPlayout(simState, myPlayerIndex);

                // 4. Backpropagation（評価値をルートまで逆伝播）
                MctsNode? currentNode = node;
                while (currentNode != null)
                {
                    currentNode.VisitCount++;
                    currentNode.WinCount += score;
                    currentNode = currentNode.Parent;
                }
            }

            var bestChild = rootNode.Children.OrderByDescending(c => c.VisitCount).FirstOrDefault();
            return bestChild?.ActionToReach ?? new GameAction(ActionType.EndTurn);
        }

        private double RunPlayout(GameState simState, int myPlayerIndex)
        {
            int depth = 0;

            while (!simState.IsTerminal() && depth < MaxPlayoutDepth)
            {
                var actions = simState.GetLegalActions();
                if (actions.Count == 0) break;

                GameAction randomAction = actions[random.Next(actions.Count)];
                simState.ApplyAction(randomAction);
                depth++;
            }

            // 盤面評価値 [-1.0, 1.0] を勝率スケール [0.0, 1.0] に正規化
            double evalScore = BoardEvaluator.Evaluate(simState.Players[myPlayerIndex], simState.Players[1 - myPlayerIndex]);
            return (evalScore + 1.0) / 2.0;
        }
    }
}