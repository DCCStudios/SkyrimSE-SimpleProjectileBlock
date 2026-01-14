#pragma once

namespace Hooks
{
	// Enhanced VFX system inspired by Strike Obstruction Systems
	enum class BlockResult {
		kBasicBlock,
		kPerfectBlock,
		kReflection
	};

	void Install();

	// Utility functions
	bool IsPlayerBlocking();
	bool PlayerHasShield();
	bool IsPhysicalProjectile(RE::Projectile* a_projectile);
	bool IsMagicProjectile(RE::Projectile* a_projectile);
	
	// Resource management
	void DrainStamina(RE::Actor* a_actor, float a_amount);
	void DrainMagicka(RE::Actor* a_actor, float a_amount);
	
	// Notifications and debug
	void DebugMessage(const std::string& a_message);
	void DebugLog(const std::string& a_message);
	void ShowBlockNotification(const char* a_type, float a_damage, float a_staminaCost);
}
