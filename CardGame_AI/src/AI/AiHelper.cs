using System;
using System.Collections.Generic;

namespace CardGame
{
    // AIで使う計算をまとめたクラス
    public static class AiHelper
    {
        // 勝利に必要なポイント（Game.CheckWinner と同じ値にする）
        public const int PointsToWin = 2;

        // たねモンスターかどうか
        public static bool IsBasicMonster(Card card)
        {
            return card is Monster monster && string.IsNullOrEmpty(monster.EvolvesFrom);
        }

        // 手札の進化モンスターを場に出せるか
        public static bool CanEvolve(Player me, Monster evolution)
        {
            if (string.IsNullOrEmpty(evolution.EvolvesFrom))
            {
                return false;
            }

            bool matchActive = me.ActiveMonster != null
                && !me.ActiveMonster.IsDefeated()
                && me.ActiveMonster.Name == evolution.EvolvesFrom;

            bool matchBench = me.BenchMonster != null
                && !me.BenchMonster.IsDefeated()
                && me.BenchMonster.Name == evolution.EvolvesFrom;

            return matchActive || matchBench;
        }

        // 技の基本ダメージ（追加ダメージの効果も含める）
        public static int GetTotalDamage(Attack attack)
        {
            int damage = attack.Damage;

            foreach (Effect effect in attack.Effects)
            {
                if (effect.Type == EffectType.ExtraDamage)
                {
                    damage += effect.Value;
                }
            }

            return damage;
        }

        // 攻撃バフ・相手のシールドを考慮した実ダメージ
        public static int GetEffectiveDamage(Attack attack, Monster attacker, Monster defender, int extraAttackBonus = 0)
        {
            int mainHit = Math.Max(0, attack.Damage + attacker.TemporaryAttackBonus + extraAttackBonus - defender.TemporaryDamageShield);
            int extraHit = 0;

            foreach (Effect effect in attack.Effects)
            {
                if (effect.Type == EffectType.ExtraDamage)
                {
                    extraHit += effect.Value;
                }
            }

            return mainHit + extraHit;
        }

        // 技の反動ダメージ合計
        public static int GetRecoilDamage(Attack attack)
        {
            int recoil = 0;

            foreach (Effect effect in attack.Effects)
            {
                if (effect.Type == EffectType.Recoil)
                {
                    recoil += effect.Value;
                }
            }

            return recoil;
        }

        // 技の自己回復量合計
        public static int GetHealSelfAmount(Attack attack)
        {
            int heal = 0;

            foreach (Effect effect in attack.Effects)
            {
                if (effect.Type == EffectType.HealSelf)
                {
                    heal += effect.Value;
                }
            }

            return heal;
        }

        // 技が指定した効果を持つか
        public static bool HasEffect(Attack attack, EffectType effectType)
        {
            foreach (Effect effect in attack.Effects)
            {
                if (effect.Type == effectType)
                {
                    return true;
                }
            }

            return false;
        }

        // エネルギーが energy 個のときに出せる最大ダメージ
        public static int GetMaxDamage(Monster monster, int energy)
        {
            int maxDamage = 0;

            foreach (Attack attack in monster.Attacks)
            {
                if (attack.RequiredEnergy <= energy)
                {
                    int damage = GetTotalDamage(attack);

                    if (damage > maxDamage)
                    {
                        maxDamage = damage;
                    }
                }
            }

            return maxDamage;
        }

        // 次のターンに出せる最大ダメージ（毎ターン エネルギーが1つ増える）
        public static int GetNextTurnDamage(Monster monster)
        {
            return GetMaxDamage(monster, monster.EnergyCount + 1);
        }

        // 今できる行動の一覧を作る
        public static List<AiMove> GetPossibleMoves(Player me, Player opponent)
        {
            List<AiMove> moves = new List<AiMove>();

            Monster? active = me.ActiveMonster;
            Monster? bench = me.BenchMonster;
            Monster? opponentActive = opponent.ActiveMonster;

            // 1. 攻撃：エネルギーが足りている技
            if (active != null && !active.IsDefeated() && opponentActive != null && !opponentActive.IsDefeated())
            {
                foreach (Attack attack in active.Attacks)
                {
                    if (attack.CanUse(active))
                    {
                        moves.Add(new AiMove(AiMoveType.Attack, attack: attack));
                    }
                }
            }

            // 2. 手札のカード（進化・たねモンスター・アイテム7種）
            foreach (Card card in me.Hand)
            {
                if (card is Monster monster)
                {
                    if (!string.IsNullOrEmpty(monster.EvolvesFrom))
                    {
                        if (CanEvolve(me, monster))
                        {
                            moves.Add(new AiMove(AiMoveType.Evolve, card: monster));
                        }
                    }
                    else if (active != null && bench == null)
                    {
                        moves.Add(new AiMove(AiMoveType.PlayMonster, card: monster));
                    }
                }
                else if (card is Item item)
                {
                    switch (item.EffectType)
                    {
                        case ItemEffectType.Heal:
                            if (CanHeal(active))
                            {
                                moves.Add(new AiMove(AiMoveType.UseHeal, card: item, healTarget: active));
                            }
                            if (CanHeal(bench))
                            {
                                moves.Add(new AiMove(AiMoveType.UseHeal, card: item, healTarget: bench));
                            }
                            break;

                        case ItemEffectType.Draw:
                            moves.Add(new AiMove(AiMoveType.UseDraw, card: item));
                            break;

                        case ItemEffectType.Poison:
                            if (active != null && !active.IsDefeated() && !active.HasPoisonNextAttack)
                            {
                                moves.Add(new AiMove(AiMoveType.UsePoison, card: item));
                            }
                            break;

                        case ItemEffectType.AttackUp:
                            if (active != null && !active.IsDefeated())
                            {
                                moves.Add(new AiMove(AiMoveType.UseAttackUp, card: item));
                            }
                            break;

                        case ItemEffectType.DefenceUp:
                            if (active != null && !active.IsDefeated())
                            {
                                moves.Add(new AiMove(AiMoveType.UseDefenceUp, card: item));
                            }
                            break;

                        case ItemEffectType.FreeRetreat:
                            if (active != null && bench != null && !bench.IsDefeated())
                            {
                                moves.Add(new AiMove(AiMoveType.UseFreeRetreat, card: item));
                            }
                            break;

                        case ItemEffectType.DestroyEnergy:
                            if (opponentActive != null && !opponentActive.IsDefeated() && opponentActive.EnergyCount > 0)
                            {
                                moves.Add(new AiMove(AiMoveType.UseDestroyEnergy, card: item));
                            }
                            break;
                    }
                }
            }

            // 3. ベンチと入れ替え（エネルギー1個消費）
            if (active != null && bench != null && !bench.IsDefeated() && active.EnergyCount >= 1)
            {
                moves.Add(new AiMove(AiMoveType.SwitchMonster));
            }

            // 4. ターン終了はいつでもできる
            moves.Add(new AiMove(AiMoveType.EndTurn));

            return moves;
        }

        // 回復アイテムで回復できるか
        private static bool CanHeal(Monster? monster)
        {
            return monster != null
                && !monster.IsDefeated()
                && monster.CurrentHP < monster.MaxHP;
        }
    }
}