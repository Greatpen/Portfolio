using System.Collections.Generic;
using System.Linq;

namespace CardGame
{
    // AIの操作クラスの共通部分
    public abstract class AiPlayerController : IPlayerController
    {
        protected Player opponent;

        public AiMove? LastMove { get; private set; }

        // このターンに選んだ行動の数（無限ループ防止）
        private int actionCount = 0;

        public MatchRecorder? Recorder { get; set; }
        public int PlayerIndex { get; set; }

        public abstract string Name { get; }

        protected AiPlayerController(Player opponent)
        {
            this.opponent = opponent;
        }

        protected abstract AiMove ChooseMove(Player me, List<AiMove> moves);

        protected abstract Monster ChooseFirstMonster(Player me, List<Monster> monsters);

        public TurnAction ChooseTurnAction(Player player)
        {
            actionCount++;

            List<AiMove> moves = AiHelper.GetPossibleMoves(player, opponent);
            AiMove move;

            if (actionCount > 30)
            {
                move = new AiMove(AiMoveType.EndTurn);
            }
            else
            {
                move = ChooseMove(player, moves);
            }

            LastMove = move;
            Record(move, player);

            if (move.Type == AiMoveType.Attack)
            {
                actionCount = 0;
                return TurnAction.Attack;
            }

            if (move.Type == AiMoveType.SwitchMonster)
            {
                return TurnAction.SwitchMonster;
            }

            if (move.Type == AiMoveType.EndTurn)
            {
                actionCount = 0;
                return TurnAction.EndTurn;
            }

            return TurnAction.UseCard;
        }

        public int ChooseCardFromHand(Player player)
        {
            if (LastMove == null || LastMove.Card == null)
            {
                return -1;
            }

            return player.Hand.IndexOf(LastMove.Card);
        }

        public Monster? ChooseMonsterToHeal(Player player)
        {
            if (LastMove == null)
            {
                return null;
            }

            return LastMove.HealTarget;
        }

        public Attack? ChooseAttack(Player player, Monster monster)
        {
            if (LastMove != null && LastMove.Attack != null && LastMove.Attack.CanUse(monster))
            {
                return LastMove.Attack;
            }

            Attack? best = null;

            foreach (Attack attack in monster.Attacks)
            {
                if (attack.CanUse(monster))
                {
                    if (best == null || AiHelper.GetTotalDamage(attack) > AiHelper.GetTotalDamage(best))
                    {
                        best = attack;
                    }
                }
            }

            return best;
        }

        public int ChooseMonsterFromHand(Player player, string prompt, bool allowSkip)
        {
            List<Monster> monsters = new List<Monster>();

            // たねモンスターのみを初期配置の候補にする
            foreach (Card card in player.Hand)
            {
                if (card is Monster monster && string.IsNullOrEmpty(monster.EvolvesFrom))
                {
                    monsters.Add(monster);
                }
            }

            if (monsters.Count == 0)
            {
                return -1;
            }

            Monster chosen = ChooseFirstMonster(player, monsters);

            if (Recorder != null)
            {
                Recorder.Add(PlayerIndex, "play_active", chosen.Name, 0);
            }

            return player.Hand.IndexOf(chosen);
        }

        private void Record(AiMove move, Player player)
        {
            if (Recorder == null)
            {
                return;
            }

            switch (move.Type)
            {
                case AiMoveType.Attack:
                    string? attacker = player.ActiveMonster?.Name;
                    int damage = (player.ActiveMonster != null && opponent.ActiveMonster != null)
                        ? AiHelper.GetEffectiveDamage(move.Attack!, player.ActiveMonster, opponent.ActiveMonster)
                        : AiHelper.GetTotalDamage(move.Attack!);
                    Recorder.Add(PlayerIndex, "attack", attacker, damage);
                    break;

                case AiMoveType.PlayMonster:
                    Recorder.Add(PlayerIndex, "play_basic", move.Card!.Name, 0);
                    break;

                case AiMoveType.Evolve:
                    Recorder.Add(PlayerIndex, "evolve", move.Card!.Name, 0);
                    break;

                case AiMoveType.UseHeal:
                case AiMoveType.UseDraw:
                case AiMoveType.UsePoison:
                case AiMoveType.UseAttackUp:
                case AiMoveType.UseDefenceUp:
                case AiMoveType.UseFreeRetreat:
                case AiMoveType.UseDestroyEnergy:
                    Recorder.Add(PlayerIndex, "play_trainer", move.Card!.Name, 0);
                    break;

                case AiMoveType.SwitchMonster:
                    Recorder.Add(PlayerIndex, "switch_monster", null, 0);
                    break;

                case AiMoveType.EndTurn:
                    Recorder.Add(PlayerIndex, "end_turn", null, 0);
                    break;
            }
        }

        public Deck ChooseDeck(Player player, List<Deck> availableDecks)
        {
            return availableDecks.First();
        }
    }
}