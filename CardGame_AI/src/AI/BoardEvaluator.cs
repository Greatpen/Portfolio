using System;

namespace CardGame
{
    // 盤面の評価関数（担当CのMCTSでも使えるようにしておく）
    // me から見た盤面の良さを -1（負け確定）～ +1（勝ち確定）で返す。
    // 重みは最初の目安なので、対戦結果を見ながら調整する。
    public static class BoardEvaluator
    {
        private const double PointsWeight = 0.60;    // ポイント差
        private const double KnockOutWeight = 0.15;  // 次のターンに相手を倒せるか（逆も）
        private const double HpWeight = 0.10;        // バトル場の残りHPの割合の差
        private const double BenchWeight = 0.05;     // ベンチにモンスターがいるか
        private const double ReadyWeight = 0.05;     // 今すぐ攻撃できるか
        private const double DeckWeight = 0.05;      // 山札が少ない（山札切れの危険）

        public static double Evaluate(Player me, Player opponent)
        {
            // 勝敗が決まっている場合
            if (me.Points >= AiHelper.PointsToWin || opponent.HasLost())
            {
                return 1.0;
            }

            if (opponent.Points >= AiHelper.PointsToWin || me.HasLost())
            {
                return -1.0;
            }

            double score = PointsWeight * (me.Points - opponent.Points) / AiHelper.PointsToWin;

            Monster? myActive = me.ActiveMonster;
            Monster? opponentActive = opponent.ActiveMonster;

            if (myActive != null && opponentActive != null)
            {
                if (AiHelper.GetNextTurnDamage(myActive) >= opponentActive.CurrentHP)
                {
                    score += KnockOutWeight;
                }

                if (AiHelper.GetNextTurnDamage(opponentActive) >= myActive.CurrentHP)
                {
                    score -= KnockOutWeight;
                }

                double myHpRate = (double)myActive.CurrentHP / myActive.MaxHP;
                double opponentHpRate = (double)opponentActive.CurrentHP / opponentActive.MaxHP;
                score += HpWeight * (myHpRate - opponentHpRate);

                if (AiHelper.GetMaxDamage(myActive, myActive.EnergyCount) > 0)
                {
                    score += ReadyWeight;
                }

                if (AiHelper.GetMaxDamage(opponentActive, opponentActive.EnergyCount) > 0)
                {
                    score -= ReadyWeight;
                }
            }

            if (me.BenchMonster != null)
            {
                score += BenchWeight;
            }

            if (opponent.BenchMonster != null)
            {
                score -= BenchWeight;
            }

            if (me.Deck.Count <= 2)
            {
                score -= DeckWeight;
            }

            if (opponent.Deck.Count <= 2)
            {
                score += DeckWeight;
            }

            // ±1 は勝敗が決まったときだけにする
            return Math.Max(-0.99, Math.Min(0.99, score));
        }
    }
}
