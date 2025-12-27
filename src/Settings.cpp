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

	// Timed Block settings (fallback when SimpleTimedBlock.esp not present)
	enableTimedBlock = ini.GetBoolValue("TimedBlock", "bEnableTimedBlock", true);
	timedBlockWindowMs = static_cast<float>(ini.GetDoubleValue("TimedBlock", "fTimedBlockWindowMs", 200.0));

	// Reflection settings
	reflectArrows = ini.GetBoolValue("Reflection", "bReflectArrows", true);
	reflectMagic = ini.GetBoolValue("Reflection", "bReflectMagic", false);
	reflectedDamageMultiplier = static_cast<float>(ini.GetDoubleValue("Reflection", "fReflectedDamageMultiplier", 1.0));

	// Debug settings
	debugLogging = ini.GetBoolValue("Debug", "bDebugLogging", false);
	debugOnScreen = ini.GetBoolValue("Debug", "bDebugOnScreen", false);

	// Clamp values
	magicDamageReduction = std::clamp(magicDamageReduction, 0.0f, 1.0f);
	projectileStaminaCostPercent = std::clamp(projectileStaminaCostPercent, 0.0f, 1.0f);
	spellStaminaCostPercent = std::clamp(spellStaminaCostPercent, 0.0f, 1.0f);
	timedBlockWindowMs = std::clamp(timedBlockWindowMs, 50.0f, 500.0f);
	blockAngle = std::clamp(blockAngle, 30.0f, 180.0f);
	reflectedDamageMultiplier = std::clamp(reflectedDamageMultiplier, 0.0f, 5.0f);

	logger::info("Settings loaded:");
	logger::info("  Enabled: {}", enableMod);
	logger::info("  Block Arrows: {}", blockArrows);
	logger::info("  Block Bolts: {}", blockBolts);
	logger::info("  Block Magic: {}", blockMagic);
	logger::info("  Magic Damage Reduction: {:.0f}%", magicDamageReduction * 100.0f);
	logger::info("  Require Shield: {}", requireShield);
	logger::info("  Block Angle: {:.0f} degrees", blockAngle);
	logger::info("  Show Block Notification: {}", showBlockNotification);
	logger::info("  Block Sound FormID: {:08X}", blockSoundFormID);
	logger::info("  Projectile Stamina Cost: {:.0f}%", projectileStaminaCostPercent * 100.0f);
	logger::info("  Spell Stamina/Magicka Cost: {:.0f}%", spellStaminaCostPercent * 100.0f);
	logger::info("  Spell Drains Magicka: {}", spellDrainsMagicka);
	logger::info("  Enable Timed Block: {}", enableTimedBlock);
	logger::info("  Timed Block Window: {:.0f}ms", timedBlockWindowMs);
	logger::info("  Reflect Arrows: {}", reflectArrows);
	logger::info("  Reflect Magic: {}", reflectMagic);
	logger::info("  Reflected Damage Multiplier: {:.0f}%", reflectedDamageMultiplier * 100.0f);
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

	// Timed Block settings
	ini.SetBoolValue("TimedBlock", "bEnableTimedBlock", enableTimedBlock);
	ini.SetDoubleValue("TimedBlock", "fTimedBlockWindowMs", timedBlockWindowMs);

	// Reflection settings
	ini.SetBoolValue("Reflection", "bReflectArrows", reflectArrows);
	ini.SetBoolValue("Reflection", "bReflectMagic", reflectMagic);
	ini.SetDoubleValue("Reflection", "fReflectedDamageMultiplier", reflectedDamageMultiplier);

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
