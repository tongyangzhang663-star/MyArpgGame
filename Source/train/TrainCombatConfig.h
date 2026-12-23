#pragma once

#include "CoreMinimal.h"

/**
 * 首个战斗切片（S1）的显式数值配置。
 * 所有玩法数值集中在此，改动时请同步记录到 Docs 验收记录中。
 */
namespace TrainCombatConfig
{
	// ---------- 测试英雄 ----------
	inline constexpr float HeroMaxHealth = 1000.f;
	inline constexpr float HeroMaxStamina = 100.f;
	inline constexpr float MoveSpeed = 500.f;
	inline constexpr float CameraFOV = 90.f;

	// ---------- 目标选择与普攻 ----------
	inline constexpr float LockRange = 2000.f;            // 20 m 自动锁敌
	inline constexpr float AttackRange = 400.f;           // 4 m 攻击距离
	inline constexpr float BasicAttackDamage = 100.f;
	inline constexpr float EnhancedAttackDamage = 130.f;
	inline constexpr float AttackInterval = 0.6f;         // 同一目标 0.6 s
	inline constexpr float AttackCooldownEffectDuration = 0.6f;

	// ---------- Q 技能 ----------
	inline constexpr float QDamage = 250.f;
	inline constexpr float QCooldown = 6.f;

	// ---------- 闪避与耐力 ----------
	inline constexpr float DodgeStaminaCost = 25.f;
	inline constexpr float InvincibilityDuration = 0.3f;  // 无敌帧 0.3 s
	inline constexpr float StaminaRegenDelay = 1.f;       // 消耗后 1 s 开始恢复
	inline constexpr float StaminaRegenPerSecond = 20.f;

	// ---------- 闪避攻击（闪避成功触发；第一次左键普攻转为闪避攻击后消耗，或 3 s 自动结束） ----------
	inline constexpr float EnhancedDuration = 3.f;

	// ---------- 调试重置 ----------
	inline constexpr float HeroResetDelay = 2.f;

	// ---------- 训练假人 ----------
	inline constexpr float DummyMaxHealth = 10000.f;
	inline constexpr float DummyResetDelay = 2.f;
	inline constexpr float DummyAttackRange = 300.f;      // 3 m 横扫范围
	inline constexpr float DummyAttackInterval = 5.f;     // 每 5 s 开始一次
	inline constexpr float DummyWindup = 1.0f;            // 前摇 1.0 s
	inline constexpr float DummyAttackDamage = 50.f;
}
