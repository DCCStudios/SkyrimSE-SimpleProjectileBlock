#pragma once

class Settings
{
public:
	static Settings* GetSingleton()
	{
		static Settings singleton;
		return &singleton;
	}

	void Load();
	void Save();

	// General settings
	bool  enableMod{ true };
	bool  blockArrows{ true };
	bool  blockBolts{ true };
	bool  blockMagic{ false };
	float magicDamageReduction{ 0.5f };  // Magic damage multiplier when blocking
	float projectileDamageReduction{ 0.5f }; // Projectile damage multiplier when blocking
	bool  requireShield{ false };         // Only block with shield equipped
	float blockAngle{ 120.0f };           // Blocking cone angle in degrees (120 = +/- 60 from forward)

	// Stamina/Magicka cost settings
	float projectileStaminaCostPercent{ 0.5f };  // 50% of damage goes to stamina
	float spellStaminaCostPercent{ 0.2f };       // 20% of spell damage goes to stamina
	bool  spellDrainsMagicka{ false };           // If true, spells drain magicka instead of stamina
	bool  projectileDrainsMagicka{ false };     // If true, projectiles drain magicka instead of stamina

	// Notifications
	bool showBlockNotification{ false };  // Show notification when blocking projectile

	// Sound settings
	RE::FormID blockSoundFormID{ 0x0001834E };  // NPCHumanCombatShieldBlock by default

	// Timed Block settings (used when SimpleTimedBlock.esp is not present)
	bool  enableTimedBlock{ true };       // Enable timed block feature
	float timedBlockWindowMs{ 200.0f };   // Timed block window in milliseconds

	// Reflection settings (timed block reflects projectiles)
	bool  reflectArrows{ true };          // Reflect arrows on timed block
	bool  reflectMagic{ false };          // Reflect magic projectiles on timed block
	float reflectedDamageMultiplier{ 1.0f }; // Damage multiplier for reflected projectiles (1.0 = original damage)

	// VFX settings (Core Impact Framework integration)
	bool  enableBlockVFX{ true };         // Enable sparks/effects on projectile block
	bool  enableMagicBlockVFX{ true };    // Enable VFX on magic projectile blocks
	bool  useCoreImpactFramework{ true }; // Let projectile impact with 0 damage for Core Impact Framework compatibility
	bool  enableTripleSparks{ true };     // Spawn 3 spark effects instead of 1 (more visual impact, higher performance cost)

	// Enhanced VFX system (SOS-inspired)
	int   vfxExplosionIndex{ 0 };         // Which explosion effect to use (0-11, 11 = impact effect)
	float vfxOffsetDistance{ 80.0f };     // Distance from actor to spawn effects
	float vfxHeightOffset{ 100.0f };      // Base height offset for effects
	bool  useCameraRelativeVFX{ true };   // Use camera-relative positioning like SOS
	
	// Skill-based blocking settings
	bool  useSkillBasedChance{ false };   // Enable skill-based blocking chance
	float baseBlockChance{ 35.0f };       // Base chance to block at 0 block skill (0-100%)
	float maxBlockChance{ 100.0f };       // Maximum chance at 100 block skill (0-100%)
	// Note: Timed blocks always have 100% chance

	// Debug settings
	bool debugLogging{ false };           // Log to file
	bool debugOnScreen{ false };          // Show on-screen debug messages

private:
	Settings() = default;
	Settings(const Settings&) = delete;
	Settings(Settings&&) = delete;
	~Settings() = default;

	Settings& operator=(const Settings&) = delete;
	Settings& operator=(Settings&&) = delete;
};
