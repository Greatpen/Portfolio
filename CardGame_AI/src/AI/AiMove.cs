namespace CardGame
{
    // AIが選ぶ行動の種類
    public enum AiMoveType
    {
        Attack,           // 攻撃する
        PlayMonster,      // たねモンスターをベンチに出す
        Evolve,           // 場のモンスターを進化させる
        UseHeal,          // 回復アイテムを使う
        UseDraw,          // ドローアイテムを使う
        UsePoison,        // 毒の塗り薬を使う
        UseAttackUp,      // 強い意志を使う
        UseDefenceUp,     // 硬い意志を使う
        UseFreeRetreat,   // 無料交代を使う
        UseDestroyEnergy, // エネルギー破壊を使う
        SwitchMonster,    // エネルギーを1消費してバトル場とベンチを入れ替える
        EndTurn           // ターンを終了する
    }

    // AIが選ぶ1つの行動
    public class AiMove
    {
        public AiMoveType Type { get; }
        public Attack? Attack { get; }
        public Card? Card { get; }
        public Monster? HealTarget { get; }

        public AiMove(
            AiMoveType type,
            Attack? attack = null,
            Card? card = null,
            Monster? healTarget = null)
        {
            Type = type;
            Attack = attack;
            Card = card;
            HealTarget = healTarget;
        }
    }
}