#include "Settings.h"

void Settings::Load()
{
	constexpr auto path = L"Data/SKSE/Plugins/SimpleProjectileBlock.ini";

	CSimpleIniA ini;
	ini.SetUnicode();

	ini.LoadFile(path);

	// General settings
	enableMod = ini.GetBoolValue("General", "bEnabled", true);
	blockArrows = ini.GetBoolValue("General", "bBlockArrows", true);
	blockBolts = ini.GetBoolValue("General", "bBlockBolts", true);
	blockMagic = ini.GetBoolValue("General", "bBlockMagic", false);
	magicDamageReduction = static_cast<float>(ini.GetDoubleValue("General", "fMagicDamageReduction", 0.5));
	projectileDamageReduction = static_cast<float>(ini.GetDoubleValue("General", "fProjectileDamageReduction", 0.5));
	requireShield = ini.GetBoolValue("General", "bRequireShield", false);
	blockAngle = static_cast<float>(ini.GetDoubleValue("General", "fBlockAngle", 120.0));
	showBlockNotification = ini.GetBoolValue("General", "bShowNotification", false);

	// Sound settings - parse hex FormID
	const char* soundFormIDStr = ini.GetValue("Sound", "sBlockSoundFormID", "0001834E");
	if (soundFormIDStr) {
		blockSoundFormID = std::stoul(soundFormIDStr, nullptr, 16);
	}

	// Stamina/Magicka cost settings
	projectileStaminaCostPercent = static_cast<float>(ini.GetDoubleValue("StaminaDamage", "fProjectileStaminaCostPercent", 0.5));
	spellStaminaCostPercent = static_cast<float>(ini.GetDoubleValue("StaminaDamage", "fSpellStaminaCostPercent", 0.2));
	spellDrainsMagicka = ini.GetBoolValue("StaminaDamage", "bSpellDrainsMagicka", false);
	projectileDrainsMagicka = ini.GetBoolValue("StaminaDamage", "bProjectileDrainsMagicka", false);

	// Timed Block settings (fallback when SimpleTimedBlock.esp not present)
	enableTimedBlock = ini.GetBoolValue("TimedBlock", "bEnableTimedBlock", true);
	timedBlockWindowMs = static_cast<float>(ini.GetDoubleValue("TimedBlock", "fTimedBlockWindowMs", 200.0));

	// Reflection settings
	reflectArrows = ini.GetBoolValue("Reflection", "bReflectArrows", true);
	reflectMagic = ini.GetBoolValue("Reflection", "bReflectMagic", false);
	reflectedDamageMultiplier = static_cast<float>(ini.GetDoubleValue("Reflection", "fReflectedDamageMultiplier", 1.0));

	// VFX settings
	enableBlockVFX = ini.GetBoolValue("VFX", "bEnableBlockVFX", true);
	enableMagicBlockVFX = ini.GetBoolValue("VFX", "bEnableMagicBlockVFX", true);
	useCoreImpactFramework = ini.GetBoolValue("VFX", "bUseCoreImpactFramework", true);
	enableTripleSparks = ini.GetBoolValue("VFX", "bEnableTripleSparks", true);

	// Enhanced VFX settings
	vfxExplosionIndex = static_cast<int>(ini.GetLongValue("VFX", "iVFXExplosionIndex", 0));
	vfxOffsetDistance = static_cast<float>(ini.GetDoubleValue("VFX", "fVFXOffsetDistance", 80.0));
	vfxHeightOffset = static_cast<float>(ini.GetDoubleValue("VFX", "fVFXHeightOffset", 100.0));
	useCameraRelativeVFX = ini.GetBoolValue("VFX", "bUseCameraRelativeVFX", true);
	
	// Skill-based blocking settings
	useSkillBasedChance = ini.GetBoolValue("SkillChance", "bUseSkillBasedChance", false);
	baseBlockChance = static_cast<float>(ini.GetDoubleValue("SkillChance", "fBaseBlockChance", 35.0));
	maxBlockChance = static_cast<float>(ini.GetDoubleValue("SkillChance", "fMaxBlockChance", 100.0));

	// Debug settings
	debugLogging = ini.GetBoolValue("Debug", "bDebugLogging", false);
	debugOnScreen = ini.GetBoolValue("Debug", "bDebugOnScreen", false);

	// Clamp values
	magicDamageReduction = std::clamp(magicDamageReduction, 0.0f, 1.0f);
	projectileDamageReduction = std::clamp(projectileDamageReduction, 0.0f, 1.0f);
	projectileStaminaCostPercent = std::clamp(projectileStaminaCostPercent, 0.0f, 1.0f);
	spellStaminaCostPercent = std::clamp(spellStaminaCostPercent, 0.0f, 1.0f);
	timedBlockWindowMs = std::clamp(timedBlockWindowMs, 50.0f, 500.0f);
	blockAngle = std::clamp(blockAngle, 30.0f, 180.0f);
	reflectedDamageMultiplier = std::clamp(reflectedDamageMultiplier, 0.0f, 5.0f);
	baseBlockChance = std::clamp(baseBlockChance, 0.0f, 100.0f);
	maxBlockChance = std::clamp(maxBlockChance, baseBlockChance, 100.0f);
	vfxExplosionIndex = std::clamp(vfxExplosionIndex, 0, 11);
	vfxOffsetDistance = std::clamp(vfxOffsetDistance, 10.0f, 200.0f);
	vfxHeightOffset = std::clamp(vfxHeightOffset, 50.0f, 200.0f);

	logger::info("Settings loaded:");
	logger::info("  Enabled: {}", enableMod);
	logger::info("  Block Arrows: {}", blockArrows);
	logger::info("  Block Bolts: {}", blockBolts);
	logger::info("  Block Magic: {}", blockMagic);
	logger::info("  Magic Damage Reduction: {:.0f}%", magicDamageReduction * 100.0f);
	logger::info("  Projectile Damage Reduction: {:.0f}%", projectileDamageReduction * 100.0f);
	logger::info("  Require Shield: {}", requireShield);
	logger::info("  Block Angle: {:.0f} degrees", blockAngle);
	logger::info("  Show Block Notification: {}", showBlockNotification);
	logger::info("  Block Sound FormID: {:08X}", blockSoundFormID);
	logger::info("  Projectile Stamina Cost: {:.0f}%", projectileStaminaCostPercent * 100.0f);
	logger::info("  Spell Stamina/Magicka Cost: {:.0f}%", spellStaminaCostPercent * 100.0f);
	logger::info("  Spell Drains Magicka: {}", spellDrainsMagicka);
	logger::info("  Projectile Drains Magicka: {}", projectileDrainsMagicka);
	logger::info("  Enable Timed Block: {}", enableTimedBlock);
	logger::info("  Timed Block Window: {:.0f}ms", timedBlockWindowMs);
	logger::info("  Reflect Arrows: {}", reflectArrows);
	logger::info("  Reflect Magic: {}", reflectMagic);
	logger::info("  Reflected Damage Multiplier: {:.0f}%", reflectedDamageMultiplier * 100.0f);
	logger::info("  Enable Block VFX: {}", enableBlockVFX);
	logger::info("  Enable Magic Block VFX: {}", enableMagicBlockVFX);
	logger::info("  Enable Triple Sparks: {}", enableTripleSparks);
	logger::info("  VFX Explosion Index: {}", vfxExplosionIndex);
	logger::info("  VFX Offset Distance: {:.0f}", vfxOffsetDistance);
	logger::info("  VFX Height Offset: {:.0f}", vfxHeightOffset);
	logger::info("  Use Camera Relative VFX: {}", useCameraRelativeVFX);
	logger::info("  Use Skill-Based Chance: {}", useSkillBasedChance);
	logger::info("  Base Block Chance: {:.0f}%", baseBlockChance);
	logger::info("  Max Block Chance: {:.0f}%", maxBlockChance);
	logger::info("  Debug Logging: {}", debugLogging);
	logger::info("  Debug On Screen: {}", debugOnScreen);
}

void Settings::Save()
{
	constexpr auto path = L"Data/SKSE/Plugins/SimpleProjectileBlock.ini";

	CSimpleIniA ini;
	ini.SetUnicode();

	// Load existing to preserve any unmanaged settings
	ini.LoadFile(path);

	// General settings
	ini.SetBoolValue("General", "bEnabled", enableMod);
	ini.SetBoolValue("General", "bBlockArrows", blockArrows);
	ini.SetBoolValue("General", "bBlockBolts", blockBolts);
	ini.SetBoolValue("General", "bBlockMagic", blockMagic);
	ini.SetDoubleValue("General", "fMagicDamageReduction", magicDamageReduction);
	ini.SetDoubleValue("General", "fProjectileDamageReduction", projectileDamageReduction);
	ini.SetBoolValue("General", "bRequireShield", requireShield);
	ini.SetDoubleValue("General", "fBlockAngle", blockAngle);
	ini.SetBoolValue("General", "bShowNotification", showBlockNotification);

	// Sound settings - format as hex
	char hexBuffer[16];
	snprintf(hexBuffer, sizeof(hexBuffer), "%08X", blockSoundFormID);
	ini.SetValue("Sound", "sBlockSoundFormID", hexBuffer);

	// Stamina/Magicka cost settings
	ini.SetDoubleValue("StaminaDamage", "fProjectileStaminaCostPercent", projectileStaminaCostPercent);
	ini.SetDoubleValue("StaminaDamage", "fSpellStaminaCostPercent", spellStaminaCostPercent);
	ini.SetBoolValue("StaminaDamage", "bSpellDrainsMagicka", spellDrainsMagicka);
	ini.SetBoolValue("StaminaDamage", "bProjectileDrainsMagicka", projectileDrainsMagicka);

	// Timed Block settings
	ini.SetBoolValue("TimedBlock", "bEnableTimedBlock", enableTimedBlock);
	ini.SetDoubleValue("TimedBlock", "fTimedBlockWindowMs", timedBlockWindowMs);

	// Reflection settings
	ini.SetBoolValue("Reflection", "bReflectArrows", reflectArrows);
	ini.SetBoolValue("Reflection", "bReflectMagic", reflectMagic);
	ini.SetDoubleValue("Reflection", "fReflectedDamageMultiplier", reflectedDamageMultiplier);

	// VFX settings
	ini.SetBoolValue("VFX", "bEnableBlockVFX", enableBlockVFX);
	ini.SetBoolValue("VFX", "bEnableMagicBlockVFX", enableMagicBlockVFX);
	ini.SetBoolValue("VFX", "bUseCoreImpactFramework", useCoreImpactFramework);
	ini.SetBoolValue("VFX", "bEnableTripleSparks", enableTripleSparks);

	// Enhanced VFX settings
	ini.SetLongValue("VFX", "iVFXExplosionIndex", vfxExplosionIndex);
	ini.SetDoubleValue("VFX", "fVFXOffsetDistance", vfxOffsetDistance);
	ini.SetDoubleValue("VFX", "fVFXHeightOffset", vfxHeightOffset);
	ini.SetBoolValue("VFX", "bUseCameraRelativeVFX", useCameraRelativeVFX);
	
	// Skill-based blocking settings
	ini.SetBoolValue("SkillChance", "bUseSkillBasedChance", useSkillBasedChance);
	ini.SetDoubleValue("SkillChance", "fBaseBlockChance", baseBlockChance);
	ini.SetDoubleValue("SkillChance", "fMaxBlockChance", maxBlockChance);

	// Debug settings
	ini.SetBoolValue("Debug", "bDebugLogging", debugLogging);
	ini.SetBoolValue("Debug", "bDebugOnScreen", debugOnScreen);

	SI_Error rc = ini.SaveFile(path);
	if (rc < 0) {
		logger::error("Failed to save INI file!");
		return;
	}

	logger::info("Settings saved to INI");
}
