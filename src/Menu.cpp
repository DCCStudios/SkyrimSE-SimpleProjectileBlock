#include "Menu.h"
#include "Settings.h"
#include "SKSEMenuFramework.h"

namespace Menu
{
    namespace State
    {
        // Session values - these are what we edit in the UI
        // They start as copies of the saved settings and can be modified freely
        // Only when user clicks "Save" are they written to INI
        
        inline bool initialized{ false };
        inline bool hasUnsavedChanges{ false };
        
	// General settings
	inline bool  enableMod{ true };
	inline bool  blockArrows{ true };
	inline bool  blockBolts{ true };
	inline bool  blockMagic{ false };
	inline float magicDamageReduction{ 0.5f };
	inline float projectileDamageReduction{ 0.5f };
        inline bool  requireShield{ false };
        inline float blockAngle{ 120.0f };
        inline bool  showBlockNotification{ false };
        
	// Stamina/Magicka cost
	inline float projectileStaminaCostPercent{ 0.5f };
	inline float spellStaminaCostPercent{ 0.2f };
	inline bool  spellDrainsMagicka{ false };
	inline bool  projectileDrainsMagicka{ false };
        
        // Timed Block
        inline bool  enableTimedBlock{ true };
        inline float timedBlockWindowMs{ 200.0f };
        
        // Reflection
        inline bool  reflectArrows{ true };
        inline bool  reflectMagic{ false };
        inline float reflectedDamageMultiplier{ 1.0f };
        
	// VFX
	inline bool enableBlockVFX{ true };
	inline bool enableMagicBlockVFX{ true };
	inline bool useCoreImpactFramework{ true };
	inline bool enableTripleSparks{ true };

	// Enhanced VFX
	inline int   vfxExplosionIndex{ 0 };
	inline float vfxOffsetDistance{ 80.0f };
	inline float vfxHeightOffset{ 100.0f };
	inline bool  useCameraRelativeVFX{ true };
        
        // Skill-based chance
        inline bool  useSkillBasedChance{ false };
        inline float baseBlockChance{ 35.0f };
        inline float maxBlockChance{ 100.0f };
        
        // Debug
        inline bool debugLogging{ false };
        inline bool debugOnScreen{ false };
        
        void LoadFromSettings()
        {
            auto* settings = Settings::GetSingleton();
            
			enableMod = settings->enableMod;
			blockArrows = settings->blockArrows;
			blockBolts = settings->blockBolts;
			blockMagic = settings->blockMagic;
			magicDamageReduction = settings->magicDamageReduction;
			projectileDamageReduction = settings->projectileDamageReduction;
            requireShield = settings->requireShield;
            blockAngle = settings->blockAngle;
            showBlockNotification = settings->showBlockNotification;
            
			projectileStaminaCostPercent = settings->projectileStaminaCostPercent;
			spellStaminaCostPercent = settings->spellStaminaCostPercent;
			spellDrainsMagicka = settings->spellDrainsMagicka;
			projectileDrainsMagicka = settings->projectileDrainsMagicka;
            
            enableTimedBlock = settings->enableTimedBlock;
            timedBlockWindowMs = settings->timedBlockWindowMs;
            
            reflectArrows = settings->reflectArrows;
            reflectMagic = settings->reflectMagic;
            reflectedDamageMultiplier = settings->reflectedDamageMultiplier;
            
			enableBlockVFX = settings->enableBlockVFX;
			enableMagicBlockVFX = settings->enableMagicBlockVFX;
			useCoreImpactFramework = settings->useCoreImpactFramework;
			enableTripleSparks = settings->enableTripleSparks;

			vfxExplosionIndex = settings->vfxExplosionIndex;
			vfxOffsetDistance = settings->vfxOffsetDistance;
			vfxHeightOffset = settings->vfxHeightOffset;
			useCameraRelativeVFX = settings->useCameraRelativeVFX;
            
            useSkillBasedChance = settings->useSkillBasedChance;
            baseBlockChance = settings->baseBlockChance;
            maxBlockChance = settings->maxBlockChance;
            
            debugLogging = settings->debugLogging;
            debugOnScreen = settings->debugOnScreen;
            
            hasUnsavedChanges = false;
            initialized = true;
        }
        
        void ApplyToSettings()
        {
            auto* settings = Settings::GetSingleton();
            
			settings->enableMod = enableMod;
			settings->blockArrows = blockArrows;
			settings->blockBolts = blockBolts;
			settings->blockMagic = blockMagic;
			settings->magicDamageReduction = magicDamageReduction;
			settings->projectileDamageReduction = projectileDamageReduction;
            settings->requireShield = requireShield;
            settings->blockAngle = blockAngle;
            settings->showBlockNotification = showBlockNotification;
            
			settings->projectileStaminaCostPercent = projectileStaminaCostPercent;
			settings->spellStaminaCostPercent = spellStaminaCostPercent;
			settings->spellDrainsMagicka = spellDrainsMagicka;
			settings->projectileDrainsMagicka = projectileDrainsMagicka;
            
            settings->enableTimedBlock = enableTimedBlock;
            settings->timedBlockWindowMs = timedBlockWindowMs;
            
            settings->reflectArrows = reflectArrows;
            settings->reflectMagic = reflectMagic;
            settings->reflectedDamageMultiplier = reflectedDamageMultiplier;
            
			settings->enableBlockVFX = enableBlockVFX;
			settings->enableMagicBlockVFX = enableMagicBlockVFX;
			settings->useCoreImpactFramework = useCoreImpactFramework;
			settings->enableTripleSparks = enableTripleSparks;

			settings->vfxExplosionIndex = vfxExplosionIndex;
			settings->vfxOffsetDistance = vfxOffsetDistance;
			settings->vfxHeightOffset = vfxHeightOffset;
			settings->useCameraRelativeVFX = useCameraRelativeVFX;
            
            settings->useSkillBasedChance = useSkillBasedChance;
            settings->baseBlockChance = baseBlockChance;
            settings->maxBlockChance = maxBlockChance;
            
            settings->debugLogging = debugLogging;
            settings->debugOnScreen = debugOnScreen;
        }
        
        void RevertToSaved()
        {
            LoadFromSettings();
        }
    }

    void Register()
    {
        if (!SKSEMenuFramework::IsInstalled()) {
            logger::warn("SKSE Menu Framework not installed, in-game menu disabled");
            return;
        }
        
        SKSEMenuFramework::SetSection("Simple Projectile Block");
        SKSEMenuFramework::AddSectionItem("Settings", RenderSettings);
        
        logger::info("SKSE Menu Framework menu registered");
    }

    void __stdcall RenderSettings()
    {
        // Initialize state on first render
        if (!State::initialized) {
            State::LoadFromSettings();
        }
        
        // Header with unsaved indicator
        ImGui::Text("Simple Projectile Block - Settings");
        if (State::hasUnsavedChanges) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "(Unsaved changes)");
        }
        ImGui::Separator();
        
        // ===== GENERAL SECTION =====
        if (ImGui::CollapsingHeader("General", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (ImGui::Checkbox("Enable Mod", &State::enableMod)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Master toggle for the entire mod.");
            }
            
            ImGui::Spacing();
            
            if (ImGui::Checkbox("Block Arrows", &State::blockArrows)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Block incoming arrows while blocking.");
            }
            
            if (ImGui::Checkbox("Block Bolts", &State::blockBolts)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Block incoming crossbow bolts while blocking.");
            }
            
            if (ImGui::Checkbox("Block Magic", &State::blockMagic)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Block incoming spell projectiles while blocking.\nDamage is reduced based on settings below.");
            }
            
            if (State::blockMagic) {
                ImGui::Indent();
                // Convert to percentage for display (0-100), store as 0-1
                float magicReductionPercent = State::magicDamageReduction * 100.0f;
                if (ImGui::SliderFloat("Magic Damage Reduction", &magicReductionPercent, 0.0f, 100.0f, "%.0f%%")) {
                    State::magicDamageReduction = magicReductionPercent / 100.0f;
                    State::hasUnsavedChanges = true;
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("How much magic damage is reduced when blocking.\n0%% = No reduction (full damage)\n100%% = Complete block (no damage)");
                }
                ImGui::Unindent();
            }

            ImGui::Spacing();

            if (ImGui::Checkbox("Block Arrows", &State::blockArrows)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Block incoming arrows when blocking.");
            }

            if (State::blockArrows) {
                ImGui::Indent();
                // Convert to percentage for display (0-100), store as 0-1
                float projectileReductionPercent = State::projectileDamageReduction * 100.0f;
                if (ImGui::SliderFloat("Projectile Damage Reduction", &projectileReductionPercent, 0.0f, 100.0f, "%.0f%%")) {
                    State::projectileDamageReduction = projectileReductionPercent / 100.0f;
                    State::hasUnsavedChanges = true;
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("How much projectile damage is reduced when blocking.\n0%% = No reduction (full damage)\n100%% = Complete block (no damage)");
                }
                ImGui::Unindent();
            }

            if (ImGui::Checkbox("Block Bolts", &State::blockBolts)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Block incoming crossbow bolts when blocking.");
            }
            
            ImGui::Spacing();
            
            if (ImGui::Checkbox("Require Shield", &State::requireShield)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Only block projectiles when a shield is equipped.");
            }
            
            if (ImGui::SliderFloat("Block Angle", &State::blockAngle, 30.0f, 180.0f, "%.0f degrees")) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Blocking cone angle.\n120 = Can block projectiles within 60 degrees of forward.\n180 = Can block projectiles from any direction in front.");
            }
            
            if (ImGui::Checkbox("Show Block Notification", &State::showBlockNotification)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Show a notification when a projectile is blocked.");
            }
        }
        
        // ===== STAMINA COST SECTION =====
        if (ImGui::CollapsingHeader("Stamina/Magicka Cost", ImGuiTreeNodeFlags_DefaultOpen)) {
            // Convert to percentage for display (0-100), store as 0-1
            float projStaminaPercent = State::projectileStaminaCostPercent * 100.0f;
            if (ImGui::SliderFloat("Projectile Stamina Cost", &projStaminaPercent, 0.0f, 100.0f, "%.0f%%")) {
                State::projectileStaminaCostPercent = projStaminaPercent / 100.0f;
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Percentage of projectile damage that drains stamina/magicka.");
            }

            if (ImGui::Checkbox("Projectile Drains Magicka Instead", &State::projectileDrainsMagicka)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("If enabled, blocking projectiles drains magicka instead of stamina.");
            }
            
            float spellStaminaPercent = State::spellStaminaCostPercent * 100.0f;
            if (ImGui::SliderFloat("Spell Stamina Cost", &spellStaminaPercent, 0.0f, 100.0f, "%.0f%%")) {
                State::spellStaminaCostPercent = spellStaminaPercent / 100.0f;
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Percentage of spell damage that drains stamina/magicka.");
            }
            
            if (ImGui::Checkbox("Spell Drains Magicka Instead", &State::spellDrainsMagicka)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("If enabled, blocking spells drains magicka instead of stamina.");
            }
        }
        
        // ===== TIMED BLOCK SECTION =====
        if (ImGui::CollapsingHeader("Timed Block (Fallback)")) {
            ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), 
                "These settings are only used when SimpleTimedBlock.esp is not installed.");
            ImGui::Spacing();
            
            if (ImGui::Checkbox("Enable Timed Block", &State::enableTimedBlock)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Enable the built-in timed block feature.");
            }
            
            if (State::enableTimedBlock) {
                ImGui::Indent();
                if (ImGui::SliderFloat("Timed Block Window", &State::timedBlockWindowMs, 50.0f, 500.0f, "%.0f ms")) {
                    State::hasUnsavedChanges = true;
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Time window after starting to block in which a timed block can occur.");
                }
                ImGui::Unindent();
            }
        }
        
        // ===== REFLECTION SECTION =====
        if (ImGui::CollapsingHeader("Projectile Reflection", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), 
                "Timed blocks can reflect projectiles back at the attacker.");
            ImGui::Spacing();
            
            if (ImGui::Checkbox("Reflect Arrows", &State::reflectArrows)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Reflect arrows and bolts back at the attacker on a timed block.");
            }
            
            if (ImGui::Checkbox("Reflect Magic", &State::reflectMagic)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Reflect magic projectiles back at the caster on a timed block.");
            }
            
            if (State::reflectArrows || State::reflectMagic) {
                ImGui::Spacing();
                // Convert to percentage for display (0-500%), store as 0-5
                float reflectDmgPercent = State::reflectedDamageMultiplier * 100.0f;
                if (ImGui::SliderFloat("Reflected Damage", &reflectDmgPercent, 0.0f, 500.0f, "%.0f%%")) {
                    State::reflectedDamageMultiplier = reflectDmgPercent / 100.0f;
                    State::hasUnsavedChanges = true;
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Damage multiplier for reflected projectiles.\n100%% = Original damage\n200%% = Double damage\n50%% = Half damage");
                }
            }
        }
        
        // ===== VFX SECTION =====
        if (ImGui::CollapsingHeader("Visual Effects (Core Impact Framework)", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), 
                "Requires Core Impact Framework to be installed.");
            ImGui::Spacing();
            
            if (ImGui::Checkbox("Enable Block VFX", &State::enableBlockVFX)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Enable spark effects when blocking arrows and bolts.\nSparks appear at the impact location on your shield/weapon.");
            }
            
            if (ImGui::Checkbox("Enable Magic Block VFX", &State::enableMagicBlockVFX)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Enable elemental effects when blocking magic projectiles.\nFire shows flames, frost shows ice crystals, etc.");
            }
            
            ImGui::Spacing();
            
            if (ImGui::Checkbox("Use Core Impact Framework Mode", &State::useCoreImpactFramework)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("When enabled, projectiles impact normally with 0 damage.\nThis allows Core Impact Framework to display its effects.\n\nWhen disabled, projectiles are destroyed before impact\n(no Core Impact Framework effects but may be more reliable).");
            }
            
            ImGui::Spacing();

            if (ImGui::Checkbox("Enable Triple Sparks", &State::enableTripleSparks)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("When enabled, spawns 3 spark effects with varying sizes and positions for more visual impact.\nWhen disabled, spawns a single spark effect (better performance).");
            }

            ImGui::Spacing();

            if (ImGui::Checkbox("Use Camera Relative VFX", &State::useCameraRelativeVFX)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Use camera-relative positioning for VFX effects (like Strike Obstruction Systems).\nProvides more cinematic and positionally accurate effects.");
            }

            if (State::useCameraRelativeVFX) {
                ImGui::Indent();

                if (ImGui::SliderInt("VFX Explosion Index", &State::vfxExplosionIndex, 0, 11)) {
                    State::hasUnsavedChanges = true;
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Which explosion effect to use:\n0-10 = Different explosion types\n11 = Impact effect on equipment");
                }

                if (ImGui::SliderFloat("VFX Offset Distance", &State::vfxOffsetDistance, 10.0f, 200.0f, "%.0f")) {
                    State::hasUnsavedChanges = true;
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Distance from actor to spawn VFX effects.");
                }

                if (ImGui::SliderFloat("VFX Height Offset", &State::vfxHeightOffset, 50.0f, 200.0f, "%.0f")) {
                    State::hasUnsavedChanges = true;
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Base height offset for VFX effects (adjusted for camera angle in first person).");
                }

                ImGui::Unindent();
            }
        }
        
        // ===== SKILL-BASED CHANCE SECTION =====
        if (ImGui::CollapsingHeader("Skill-Based Blocking")) {
            if (ImGui::Checkbox("Use Skill-Based Chance", &State::useSkillBasedChance)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Block chance scales with Block skill level.\nTimed blocks ALWAYS have 100%% chance regardless of skill.");
            }
            
            if (State::useSkillBasedChance) {
                ImGui::Indent();
                
                if (ImGui::SliderFloat("Base Block Chance", &State::baseBlockChance, 0.0f, 100.0f, "%.0f%%")) {
                    State::hasUnsavedChanges = true;
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Chance to block at 0 Block skill.\nDefault: 35%%");
                }
                
                if (ImGui::SliderFloat("Max Block Chance", &State::maxBlockChance, State::baseBlockChance, 100.0f, "%.0f%%")) {
                    State::hasUnsavedChanges = true;
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Chance to block at 100 Block skill.\nDefault: 100%%");
                }
                
                // Show calculated chance at player's current skill
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.5f, 0.8f, 1.0f, 1.0f), 
                    "At 50 Block skill: %.0f%% chance", 
                    State::baseBlockChance + (State::maxBlockChance - State::baseBlockChance) * 0.5f);
                
                ImGui::Unindent();
            }
        }
        
        // ===== DEBUG SECTION =====
        if (ImGui::CollapsingHeader("Debug")) {
            if (ImGui::Checkbox("Debug Logging", &State::debugLogging)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Enable detailed logging to the plugin log file.");
            }
            
            if (ImGui::Checkbox("Debug On-Screen", &State::debugOnScreen)) {
                State::hasUnsavedChanges = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Show debug messages on-screen when blocking projectiles.");
            }
        }
        
        ImGui::Separator();
        
        // ===== ACTION BUTTONS =====
        if (ImGui::Button("Save to INI")) {
            State::ApplyToSettings();
            Settings::GetSingleton()->Save();
            State::hasUnsavedChanges = false;
            RE::DebugNotification("Simple Projectile Block: Settings saved!");
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Save current settings to the INI file.\nChanges will persist across game sessions.");
        }
        
        ImGui::SameLine();
        
        if (ImGui::Button("Revert to Saved")) {
            State::RevertToSaved();
            RE::DebugNotification("Simple Projectile Block: Settings reverted!");
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Discard unsaved changes and reload from INI.");
        }
        
        ImGui::SameLine();
        
        if (ImGui::Button("Reload INI")) {
            Settings::GetSingleton()->Load();
            State::LoadFromSettings();
            RE::DebugNotification("Simple Projectile Block: INI reloaded!");
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Reload settings from the INI file on disk.");
        }
        
        // Show note about session changes
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), 
            "Note: Changes apply immediately for this session.");
        ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), 
            "Use 'Save to INI' to persist changes.");
    }
}


