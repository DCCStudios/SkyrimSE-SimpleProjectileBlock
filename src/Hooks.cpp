#include "Hooks.h"
#include "Settings.h"

namespace Hooks
{
	// Constants
	constexpr float PI = 3.14159265358979323846f;

	// Track processed projectiles to prevent multiple processing
	namespace ProcessedProjectiles
	{
		inline static std::unordered_set<RE::FormID> processedThisFrame;
		inline static std::mutex mutex;
		inline static constexpr size_t MAX_TRACKED_PROJECTILES = 64;  // Reasonable limit
		
		bool TryProcess(RE::FormID a_projectileID)
		{
			std::lock_guard<std::mutex> lock(mutex);
			
			// Prevent unbounded growth - clear if we hit the limit
			// This is safe because projectiles are processed immediately upon collision
			// and the set is just to prevent duplicate processing of the SAME projectile
			if (processedThisFrame.size() >= MAX_TRACKED_PROJECTILES) {
				processedThisFrame.clear();
			}
			
			if (processedThisFrame.contains(a_projectileID)) {
				return false;  // Already processed
			}
			processedThisFrame.insert(a_projectileID);
			return true;  // First time processing
		}
		
		void ClearProcessed()
		{
			std::lock_guard<std::mutex> lock(mutex);
			processedThisFrame.clear();
		}
	}

	// TimedBlock integration
	namespace TimedBlockIntegration
	{
		inline static bool timedBlockModLoaded = false;
		inline static RE::EffectSetting* mgef_parry_window = nullptr;
		inline static std::chrono::steady_clock::time_point lastBlockKeyPress;
		inline static bool blockKeyPressed = false;
		
		void Initialize()
		{
			// Check if SimpleTimedBlock.esp is loaded
			auto* dataHandler = RE::TESDataHandler::GetSingleton();
			if (!dataHandler) {
				return;
			}
			
			const auto* mod = dataHandler->LookupModByName("SimpleTimedBlock.esp");
			if (mod) {
				// Load the parry window magic effect (FormID 0x801)
				mgef_parry_window = dataHandler->LookupForm<RE::EffectSetting>(0x801, "SimpleTimedBlock.esp");
				if (mgef_parry_window) {
					timedBlockModLoaded = true;
					logger::info("TimedBlock integration: SimpleTimedBlock.esp detected, using its timed block window");
				}
			}
			
			if (!timedBlockModLoaded) {
				logger::info("TimedBlock integration: SimpleTimedBlock.esp not found, using INI-based timed block");
			}
		}
		
		bool IsTimedBlocking(RE::Actor* a_actor)
		{
			if (!a_actor) {
				return false;
			}
			
			auto* settings = Settings::GetSingleton();
			
			// If TimedBlock mod is loaded, check for its magic effect
			if (timedBlockModLoaded && mgef_parry_window) {
				auto* magicTarget = a_actor->AsMagicTarget();
				if (magicTarget) {
					auto activeEffects = magicTarget->GetActiveEffectList();
					if (activeEffects) {
						for (auto* effect : *activeEffects) {
							if (effect && effect->GetBaseObject() == mgef_parry_window) {
								return true;
							}
						}
					}
				}
				return false;
			}
			
			// Fallback: Use INI-based timed block window
			if (!settings->enableTimedBlock) {
				return false;
			}
			
			// Check if block was pressed within the timed block window
			auto now = std::chrono::steady_clock::now();
			auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastBlockKeyPress).count();
			return blockKeyPressed && elapsed < static_cast<long long>(settings->timedBlockWindowMs);
		}
		
		void OnBlockKeyPressed()
		{
			lastBlockKeyPress = std::chrono::steady_clock::now();
			blockKeyPressed = true;
		}
		
		void OnBlockKeyReleased()
		{
			blockKeyPressed = false;
		}
	}

	// Cached spark model paths (checked on init)
	namespace SparkEffect
	{
		inline static std::string weaponSparkPath = "Effects\\ImpactEffects\\ImpactSparks01.nif";
		inline static std::string shieldSparkPath = "Effects\\ImpactEffects\\ImpactSparks01.nif";
		inline static bool initialized = false;
		
		bool FileExists(const char* a_path)
		{
			// Check loose file first
			std::filesystem::path dataPath = std::filesystem::current_path() / "Data" / a_path;
			if (std::filesystem::exists(dataPath)) {
				return true;
			}
			
			// Check if it's in a BSA
			RE::BSResourceNiBinaryStream stream(a_path);
			return stream.good();
		}
		
		void Initialize()
		{
			if (initialized) {
				return;
			}
			initialized = true;
			
			// Priority 1: Maxsu's SimpleBlockSpark (best quality)
			if (FileExists("meshes\\Maxsu\\SimpleBlockSpark\\fxmetalsparkimpactweap.nif")) {
				weaponSparkPath = "Maxsu\\SimpleBlockSpark\\fxmetalsparkimpactweap.nif";
				shieldSparkPath = "Maxsu\\SimpleBlockSpark\\fxmetalsparkimpactshield.nif";
				logger::info("Found Maxsu SimpleBlockSpark effects");
				logger::info("  Weapon: {}", weaponSparkPath);
				logger::info("  Shield: {}", shieldSparkPath);
				return;
			}
			
			// Priority 2: Valhalla Combat effects
			if (FileExists("meshes\\ValhallaCombat\\impactWeapon.nif")) {
				weaponSparkPath = "ValhallaCombat\\impactWeapon.nif";
				shieldSparkPath = "ValhallaCombat\\impactShield.nif";
				logger::info("Found Valhalla Combat impact effects");
				logger::info("  Weapon: {}", weaponSparkPath);
				logger::info("  Shield: {}", shieldSparkPath);
				return;
			}
			
			// Priority 3: Vanilla effects
			logger::info("Using vanilla spark effects: {}", weaponSparkPath);
		}
		
		const char* GetWeaponSparkModel()
		{
			return weaponSparkPath.c_str();
		}
		
		const char* GetShieldSparkModel()
		{
			return shieldSparkPath.c_str();
		}
	}

	// Offset functions
	namespace Offset
	{
		typedef void(_fastcall* _destroyProjectile)(RE::Projectile* a_projectile);
		inline static REL::Relocation<_destroyProjectile> destroyProjectile{ RELOCATION_ID(42930, 44110) };

		// PlaceParticleEffect - from MaxsuBlockSpark
		inline RE::BSTempEffectParticle* PlaceParticleEffect(RE::TESObjectCELL* a_cell, float a_lifetime, 
			const char* a_modelName, const RE::NiMatrix3& a_normal, const RE::NiPoint3& a_pos, 
			float a_scale, std::uint32_t a_flags, RE::NiAVObject* a_target)
		{
			using func_t = decltype(&PlaceParticleEffect);
			REL::Relocation<func_t> func{ RELOCATION_ID(29219, 30072) };
			return func(a_cell, a_lifetime, a_modelName, a_normal, a_pos, a_scale, a_flags, a_target);
		}

		// Sound helpers
		inline int soundHelper_a(void* manager, RE::BSSoundHandle* a2, int a3, int a4)
		{
			using func_t = decltype(&soundHelper_a);
			REL::Relocation<func_t> func{ RELOCATION_ID(66401, 67663) };
			return func(manager, a2, a3, a4);
		}

		inline void soundHelper_b(RE::BSSoundHandle* a1, RE::NiAVObject* source_node)
		{
			using func_t = decltype(&soundHelper_b);
			REL::Relocation<func_t> func{ RELOCATION_ID(66375, 67636) };
			return func(a1, source_node);
		}

		inline char soundHelper_c(RE::BSSoundHandle* a1)
		{
			using func_t = decltype(&soundHelper_c);
			REL::Relocation<func_t> func{ RELOCATION_ID(66355, 67616) };
			return func(a1);
		}

		inline char set_sound_position(RE::BSSoundHandle* a1, float x, float y, float z)
		{
			using func_t = decltype(&set_sound_position);
			REL::Relocation<func_t> func{ RELOCATION_ID(66370, 67631) };
			return func(a1, x, y, z);
		}
	}

	// Forward declarations
	void DebugLog(const std::string& a_message);
	void DebugMessage(const std::string& a_message);

	// Get blocking equipment node for spark effect position
	RE::NiAVObject* GetBlockingEquipmentNode(RE::Actor* a_actor)
	{
		if (!a_actor) {
			return nullptr;
		}

		auto biped = a_actor->GetCurrentBiped();
		if (!biped) {
			return nullptr;
		}

		// Check left hand first (shield or weapon)
		auto leftEquip = a_actor->GetEquippedObject(true);
		if (leftEquip) {
			if (leftEquip->IsArmor()) {
				// Shield
				auto shieldNode = biped->objects[RE::BIPED_OBJECT::kShield].partClone;
				if (shieldNode) {
					return shieldNode.get();
				}
			}
		}

		// Check right hand weapon
		auto rightEquip = a_actor->GetEquippedObject(false);
		if (rightEquip && rightEquip->IsWeapon()) {
			auto* weapon = rightEquip->As<RE::TESObjectWEAP>();
			if (weapon) {
				RE::BIPED_OBJECT bipedSlot = RE::BIPED_OBJECT::kNone;
				switch (weapon->GetWeaponType()) {
				case RE::WEAPON_TYPE::kOneHandSword:
					bipedSlot = RE::BIPED_OBJECT::kOneHandSword;
					break;
				case RE::WEAPON_TYPE::kOneHandAxe:
					bipedSlot = RE::BIPED_OBJECT::kOneHandAxe;
					break;
				case RE::WEAPON_TYPE::kOneHandMace:
					bipedSlot = RE::BIPED_OBJECT::kOneHandMace;
					break;
				case RE::WEAPON_TYPE::kOneHandDagger:
					bipedSlot = RE::BIPED_OBJECT::kOneHandDagger;
					break;
				case RE::WEAPON_TYPE::kTwoHandAxe:
				case RE::WEAPON_TYPE::kTwoHandSword:
					bipedSlot = RE::BIPED_OBJECT::kTwoHandMelee;
					break;
				default:
					break;
				}

				if (bipedSlot != RE::BIPED_OBJECT::kNone) {
					auto weaponNode = biped->objects[bipedSlot].partClone;
					if (weaponNode) {
						return weaponNode.get();
					}
				}
			}
		}

		return nullptr;
	}

	// Play block impact sound - using configurable sound descriptor from INI
	void PlayBlockSound(RE::Actor* a_actor)
	{
		if (!a_actor) {
			return;
		}

		auto* settings = Settings::GetSingleton();
		RE::FormID soundFormID = settings->blockSoundFormID;

		auto* form = RE::TESForm::LookupByID(soundFormID);
		if (!form) {
			logger::warn("Block sound FormID {:08X} not found", soundFormID);
			return;
		}

		auto* soundDescriptor = form->As<RE::BGSSoundDescriptorForm>();
		if (!soundDescriptor) {
			logger::warn("FormID {:08X} is not a sound descriptor", soundFormID);
			return;
		}

		RE::BSSoundHandle handle;
		handle.soundID = static_cast<uint32_t>(-1);
		handle.assumeSuccess = false;
		*(uint32_t*)&handle.state = 0;

		auto pos = a_actor->GetPosition();
		Offset::soundHelper_a(RE::BSAudioManager::GetSingleton(), &handle, soundDescriptor->GetFormID(), 16);
		if (Offset::set_sound_position(&handle, pos.x, pos.y, pos.z)) {
			handle.SetVolume(1.0f);
			if (a_actor->Get3D()) {
				Offset::soundHelper_b(&handle, a_actor->Get3D());
			}
			Offset::soundHelper_c(&handle);
		}
	}

	// Play spark effect at blocking equipment using Maxsu's approach
	void PlayBlockSpark(RE::Actor* a_actor)
	{
		if (!a_actor || !a_actor->GetActorRuntimeData().currentProcess || 
			!a_actor->GetActorRuntimeData().currentProcess->high || !a_actor->Get3D()) {
			return;
		}

		// Check if using shield
		bool usingShield = false;
		RE::BIPED_OBJECT bipedSlot = RE::BIPED_OBJECT::kNone;
		
		auto leftEquip = a_actor->GetEquippedObject(true);
		if (leftEquip) {
			if (leftEquip->IsArmor()) {
				auto* armor = leftEquip->As<RE::TESObjectARMO>();
				if (armor && armor->IsShield()) {
					usingShield = true;
					bipedSlot = RE::BIPED_OBJECT::kShield;
				}
			} else if (leftEquip->IsWeapon()) {
				bipedSlot = RE::BIPED_OBJECT::kShield;  // Left hand weapon uses shield slot
			}
		}
		
		// If no left hand equipment, check right hand weapon
		if (bipedSlot == RE::BIPED_OBJECT::kNone) {
			auto rightEquip = a_actor->GetEquippedObject(false);
			if (rightEquip && rightEquip->IsWeapon()) {
				auto* weapon = rightEquip->As<RE::TESObjectWEAP>();
				if (weapon) {
					switch (weapon->GetWeaponType()) {
					case RE::WEAPON_TYPE::kOneHandSword:
						bipedSlot = RE::BIPED_OBJECT::kOneHandSword;
						break;
					case RE::WEAPON_TYPE::kOneHandAxe:
						bipedSlot = RE::BIPED_OBJECT::kOneHandAxe;
						break;
					case RE::WEAPON_TYPE::kOneHandMace:
						bipedSlot = RE::BIPED_OBJECT::kOneHandMace;
						break;
					case RE::WEAPON_TYPE::kOneHandDagger:
						bipedSlot = RE::BIPED_OBJECT::kOneHandDagger;
						break;
					case RE::WEAPON_TYPE::kTwoHandAxe:
					case RE::WEAPON_TYPE::kTwoHandSword:
						bipedSlot = RE::BIPED_OBJECT::kTwoHandMelee;
						break;
					default:
						break;
					}
				}
			}
		}

		auto* cell = a_actor->GetParentCell();
		if (!cell) {
			return;
		}

		// Select appropriate spark model
		const char* sparkModel = usingShield ? SparkEffect::GetShieldSparkModel() : SparkEffect::GetWeaponSparkModel();
		
		RE::NiPoint3 sparkPos;
		RE::NiMatrix3 sparkRotation;
		float sparkScale = 1.0f;
		RE::NiAVObject* targetNode = nullptr;

		// Check if player is in first person
		auto* player = a_actor->As<RE::PlayerCharacter>();
		bool isFirstPerson = player && RE::PlayerCamera::GetSingleton()->IsInFirstPerson();
		
		if (isFirstPerson) {
			// First person: Position spark in front of the player's view
			auto* camera = RE::PlayerCamera::GetSingleton();
			if (camera && camera->cameraRoot) {
				// Get camera position and direction
				auto* cameraNode = camera->cameraRoot.get();
				RE::NiPoint3 cameraPos = cameraNode->world.translate;
				
				// Get the direction the player is facing
				float angleZ = a_actor->GetAngleZ();
				float angleX = a_actor->GetAngleX();
				
				// Calculate forward direction
				RE::NiPoint3 forward;
				forward.x = std::sin(angleZ) * std::cos(angleX);
				forward.y = std::cos(angleZ) * std::cos(angleX);
				forward.z = -std::sin(angleX);
				
				// Position spark 80 units in front and slightly down from camera
				sparkPos = cameraPos + forward * 80.0f;
				sparkPos.z -= 20.0f;  // Slightly below eye level
				
				// Use identity rotation for first person
				sparkRotation.SetEulerAnglesXYZ(0, 0, 0);
				
				// Larger scale for first person visibility
				sparkScale = 1.5f;
				
				// No target node for first person (free floating)
				targetNode = nullptr;
			} else {
				// Fallback to actor position
				sparkPos = a_actor->GetPosition();
				sparkPos.z += 100.0f;
				sparkRotation.SetEulerAnglesXYZ(0, 0, 0);
				sparkScale = 1.5f;
			}
		} else {
			// Third person: Use equipment node
			if (bipedSlot == RE::BIPED_OBJECT::kNone) {
				return;
			}

			auto biped = a_actor->GetCurrentBiped();
			if (!biped) {
				return;
			}
			
			auto blockNode = biped->objects[bipedSlot].partClone;
			if (!blockNode || !blockNode.get()) {
				return;
			}

			sparkPos = blockNode->worldBound.center;
			sparkRotation = blockNode->world.rotate;
			sparkScale = 1.0f;
			targetNode = blockNode.get();
		}
		
		// Use the proper game function with relocation ID
		Offset::PlaceParticleEffect(cell, 0.0f, sparkModel, sparkRotation, sparkPos, sparkScale, 4U, targetNode);
	}

	bool IsInBlockAngle(RE::Actor* a_blocker, RE::TESObjectREFR* a_obj)
	{
		if (!a_blocker || !a_obj) {
			return false;
		}
		
		auto* settings = Settings::GetSingleton();
		float coneAngle = settings->blockAngle;  // Use INI setting, default 120 degrees
		
		auto angle = a_blocker->GetHeadingAngle(a_obj->GetPosition(), false);
		return (angle <= coneAngle && angle >= -coneAngle);
	}

	void DrainStamina(RE::Actor* a_actor, float a_amount)
	{
		if (!a_actor || a_amount <= 0.0f) {
			return;
		}
		a_actor->AsActorValueOwner()->RestoreActorValue(
			RE::ACTOR_VALUE_MODIFIER::kDamage, 
			RE::ActorValue::kStamina, 
			-a_amount);
	}

	void DrainMagicka(RE::Actor* a_actor, float a_amount)
	{
		if (!a_actor || a_amount <= 0.0f) {
			return;
		}
		a_actor->AsActorValueOwner()->RestoreActorValue(
			RE::ACTOR_VALUE_MODIFIER::kDamage, 
			RE::ActorValue::kMagicka, 
			-a_amount);
	}

	void DebugLog(const std::string& a_message)
	{
		auto* settings = Settings::GetSingleton();
		if (settings->debugLogging) {
			logger::info("{}", a_message);
		}
	}

	void DebugMessage(const std::string& a_message)
	{
		auto* settings = Settings::GetSingleton();
		
		if (settings->debugOnScreen) {
			RE::DebugNotification(a_message.c_str());
		}
		
		if (settings->debugLogging) {
			logger::info("{}", a_message);
		}
	}

	// Set rotation matrix for projectile
	void SetRotationMatrix(RE::NiMatrix3& a_matrix, float sacb, float cacb, float sb)
	{
		float cb = std::sqrtf(1 - sb * sb);
		float ca = cacb / cb;
		float sa = sacb / cb;
		a_matrix.entry[0][0] = ca;
		a_matrix.entry[0][1] = -sacb;
		a_matrix.entry[0][2] = sa * sb;
		a_matrix.entry[1][0] = sa;
		a_matrix.entry[1][1] = cacb;
		a_matrix.entry[1][2] = -ca * sb;
		a_matrix.entry[2][0] = 0.0;
		a_matrix.entry[2][1] = sb;
		a_matrix.entry[2][2] = cb;
	}

	// Reset projectile owner for timed block deflection
	void ResetProjectileOwner(RE::Projectile* a_projectile, RE::Actor* a_newOwner, RE::hkpCollidable* a_collidable)
	{
		if (!a_projectile || !a_newOwner) {
			return;
		}
		
		a_projectile->SetActorCause(a_newOwner->GetActorCause());
		a_projectile->GetProjectileRuntimeData().shooter = a_newOwner->GetHandle();
		
		if (a_collidable) {
			std::uint32_t collisionFilterInfo;
			a_newOwner->GetCollisionFilterInfo(collisionFilterInfo);
			a_collidable->broadPhaseHandle.collisionFilterInfo &= (0x0000FFFF);
			a_collidable->broadPhaseHandle.collisionFilterInfo |= (collisionFilterInfo << 16);
		}
	}

	// Reflect projectile back at shooter (for TIMED blocks)
	void ReflectProjectileAtShooter(RE::Projectile* a_projectile, float a_damageMultiplier = 1.0f)
	{
		if (!a_projectile) {
			return;
		}

		auto& runtimeData = a_projectile->GetProjectileRuntimeData();
		
		// Apply damage multiplier to reflected projectile
		if (a_damageMultiplier != 1.0f) {
			runtimeData.weaponDamage *= a_damageMultiplier;
			logger::info("[REFLECT] Applied damage multiplier: {:.0f}% (new damage: {:.1f})", 
				a_damageMultiplier * 100.0f, runtimeData.weaponDamage);
		}

		runtimeData.linearVelocity *= -1.f;

		auto projectileNode = a_projectile->Get3D2();
		if (projectileNode) {
			RE::NiPoint3 direction = runtimeData.linearVelocity;
			direction.Unitize();

			a_projectile->data.angle.x = std::asin(direction.z);
			a_projectile->data.angle.z = std::atan2(direction.x, direction.y);

			if (a_projectile->data.angle.z < 0.0f) {
				a_projectile->data.angle.z += PI;
			}

			if (direction.x < 0.0f) {
				a_projectile->data.angle.z += PI;
			}

			SetRotationMatrix(projectileNode->local.rotate, -direction.x, direction.y, direction.z);
		}
	}

	float GetProjectileDamage(RE::Projectile* a_projectile)
	{
		if (!a_projectile) {
			return 0.0f;
		}

		auto& runtimeData = a_projectile->GetProjectileRuntimeData();
		float damage = runtimeData.weaponDamage;
		
		if (damage <= 0.0f) {
			if (auto* weapon = runtimeData.weaponSource) {
				damage += weapon->GetAttackDamage();
			}
			if (auto* ammo = runtimeData.ammoSource) {
				damage += ammo->data.damage;
			}
		}
		
		if (damage <= 0.0f) {
			damage = 20.0f;
		}
		
		return damage;
	}

	bool IsCrossbowBolt(RE::Projectile* a_projectile)
	{
		if (!a_projectile) {
			return false;
		}

		auto& runtimeData = a_projectile->GetProjectileRuntimeData();
		
		if (auto* weapon = runtimeData.weaponSource) {
			if (weapon->IsCrossbow()) {
				return true;
			}
		}

		if (auto* ammo = runtimeData.ammoSource) {
			if (ammo->IsBolt()) {
				return true;
			}
		}

		return false;
	}

	// Process projectile block
	bool ProcessProjectileBlock(RE::Actor* a_blocker, RE::Projectile* a_projectile, RE::hkpCollidable* a_projectileCollidable)
	{
		auto* settings = Settings::GetSingleton();
		
		if (!settings->enableMod) {
			return false;
		}

		if (!a_blocker || !a_projectile) {
			return false;
		}

		if (!a_blocker->IsPlayerRef()) {
			return false;
		}

		// Check if we already processed this projectile (prevents multiple triggers)
		if (!ProcessedProjectiles::TryProcess(a_projectile->GetFormID())) {
			return true;  // Already processed - return true to still skip the hit
		}

		// Log health BEFORE block processing
		float healthBefore = a_blocker->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
		logger::info("[HEALTH-CHECK] Before block - Health: {:.1f}", healthBefore);

		if (!a_blocker->IsBlocking()) {
			return false;
		}
		
		// Check if projectile is within blocking angle (widened to catch leg hits etc)
		if (!IsInBlockAngle(a_blocker, a_projectile)) {
			return false;
		}

		if (settings->requireShield) {
			auto* equippedLeft = a_blocker->GetEquippedObject(true);
			if (!equippedLeft) {
				return false;
			}
			if (auto* armor = equippedLeft->As<RE::TESObjectARMO>()) {
				if (!armor->IsShield()) {
					return false;
				}
			} else {
				return false;
			}
		}

		bool isArrow = a_projectile->Is(RE::FormType::ProjectileArrow);
		bool isMissile = a_projectile->Is(RE::FormType::ProjectileMissile);
		bool isBolt = isArrow && IsCrossbowBolt(a_projectile);
		
		if (isArrow) {
			if (isBolt && !settings->blockBolts) {
				return false;
			}
			if (!isBolt && !settings->blockArrows) {
				return false;
			}
		} else if (isMissile) {
			if (!settings->blockMagic) {
				return false;
			}
		} else {
			return false;
		}

		float originalDamage = GetProjectileDamage(a_projectile);
		float resourceCost = 0.0f;
		const char* blockType = "";
		const char* projectileType = "";
		
		// Check if this is a timed block
		bool isTimedBlock = TimedBlockIntegration::IsTimedBlocking(a_blocker);
		
		if (isArrow) {
			projectileType = isBolt ? "Bolt" : "Arrow";
			resourceCost = originalDamage * settings->projectileStaminaCostPercent;
			
			// Timed blocks cost less stamina
			if (isTimedBlock) {
				resourceCost *= 0.25f;  // 75% reduction for timed block
			}
			
			DrainStamina(a_blocker, resourceCost);
			
			if (isTimedBlock && settings->reflectArrows) {
				// TIMED BLOCK: Reflect back at shooter with damage multiplier
				blockType = "TIMED BLOCK";
				ResetProjectileOwner(a_projectile, a_blocker, a_projectileCollidable);
				ReflectProjectileAtShooter(a_projectile, settings->reflectedDamageMultiplier);
			} else {
				// REGULAR BLOCK or reflection disabled: DESTROY the projectile
				blockType = isTimedBlock ? "TIMED BLOCK" : "BLOCK";
				Offset::destroyProjectile(a_projectile);
			}
			
		} else if (isMissile) {
			projectileType = "Spell";
			resourceCost = originalDamage * settings->spellStaminaCostPercent;
			
			if (isTimedBlock) {
				resourceCost *= 0.25f;
			}
			
			if (settings->spellDrainsMagicka) {
				DrainMagicka(a_blocker, resourceCost);
			} else {
				DrainStamina(a_blocker, resourceCost);
			}
			
			if (isTimedBlock && settings->reflectMagic) {
				// TIMED BLOCK with magic reflection: Reflect back at caster
				blockType = "TIMED BLOCK";
				ResetProjectileOwner(a_projectile, a_blocker, a_projectileCollidable);
				ReflectProjectileAtShooter(a_projectile, settings->reflectedDamageMultiplier);
			} else {
				// REGULAR BLOCK or reflection disabled: Destroy magic projectile
				blockType = isTimedBlock ? "TIMED BLOCK" : "BLOCK";
				Offset::destroyProjectile(a_projectile);
			}
		}

		// Play block animation
		a_blocker->NotifyAnimationGraph("BlockHitStart");

		// Play impact VFX and sound (only once since we track processed projectiles)
		PlayBlockSpark(a_blocker);
		PlayBlockSound(a_blocker);

		// Log health AFTER block processing
		float healthAfter = a_blocker->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
		logger::info("[HEALTH-CHECK] After block - Health: {:.1f} (Before: {:.1f}, Diff: {:.1f})", 
			healthAfter, healthBefore, healthBefore - healthAfter);

		// Show notification and log
		if (settings->showBlockNotification) {
			RE::DebugNotification(fmt::format("{}ed {}!", blockType, projectileType).c_str());
		}
		
		logger::info("[{}] {} - OrigDmg:{:.1f} StaCost:{:.1f}", 
			blockType, projectileType, originalDamage, resourceCost);

		return true;
	}

	// Hook for projectile collision
	class Hook_OnProjectileCollision
	{
	public:
		static bool ShouldIgnoreHit(RE::Projectile* a_projectile, RE::hkpAllCdPointCollector* a_collector)
		{
			if (!a_collector) {
				return false;
			}

			for (auto& hit : a_collector->hits) {
				auto* refrA = RE::TESHavokUtilities::FindCollidableRef(*hit.rootCollidableA);
				auto* refrB = RE::TESHavokUtilities::FindCollidableRef(*hit.rootCollidableB);
				
				if (refrA && refrA->GetFormType() == RE::FormType::ActorCharacter) {
					if (ProcessProjectileBlock(refrA->As<RE::Actor>(), a_projectile, 
						const_cast<RE::hkpCollidable*>(hit.rootCollidableB))) {
						return true;
					}
				}
				if (refrB && refrB->GetFormType() == RE::FormType::ActorCharacter) {
					if (ProcessProjectileBlock(refrB->As<RE::Actor>(), a_projectile, 
						const_cast<RE::hkpCollidable*>(hit.rootCollidableA))) {
						return true;
					}
				}
			}
			
			return false;
		}

		static void OnArrowCollision(RE::Projectile* a_this, RE::hkpAllCdPointCollector* a_collector)
		{
			auto* settings = Settings::GetSingleton();
			auto* player = RE::PlayerCharacter::GetSingleton();
			float healthBefore = player ? player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth) : 0.0f;
			
			if (settings->debugLogging) {
				logger::info("[ARROW-COLLISION] Hook called - Projectile: {:08X}, Hits: {}, PlayerHealth: {:.1f}", 
					a_this ? a_this->GetFormID() : 0,
					a_collector ? a_collector->hits.size() : 0,
					healthBefore);
			}
			
			if (ShouldIgnoreHit(a_this, a_collector)) {
				if (settings->debugLogging) {
					float healthAfterBlock = player ? player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth) : 0.0f;
					logger::info("[ARROW-COLLISION] Block successful - ignoring hit. Health after: {:.1f} (diff: {:.1f})", 
						healthAfterBlock, healthBefore - healthAfterBlock);
				}
				return;
			}
			
			_arrowCollision(a_this, a_collector);
			
			if (settings->debugLogging && player) {
				float healthAfterHit = player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
				logger::info("[ARROW-COLLISION] Passed to original handler. Health after: {:.1f} (diff: {:.1f})", 
					healthAfterHit, healthBefore - healthAfterHit);
			}
		}

		static void OnMissileCollision(RE::Projectile* a_this, RE::hkpAllCdPointCollector* a_collector)
		{
			auto* settings = Settings::GetSingleton();
			auto* player = RE::PlayerCharacter::GetSingleton();
			float healthBefore = player ? player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth) : 0.0f;
			
			if (settings->debugLogging) {
				logger::info("[MISSILE-COLLISION] Hook called - Projectile: {:08X}, Hits: {}, PlayerHealth: {:.1f}", 
					a_this ? a_this->GetFormID() : 0,
					a_collector ? a_collector->hits.size() : 0,
					healthBefore);
			}
			
			if (ShouldIgnoreHit(a_this, a_collector)) {
				if (settings->debugLogging) {
					float healthAfterBlock = player ? player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth) : 0.0f;
					logger::info("[MISSILE-COLLISION] Block successful - ignoring hit. Health after: {:.1f} (diff: {:.1f})", 
						healthAfterBlock, healthBefore - healthAfterBlock);
				}
				return;
			}
			
			_missileCollision(a_this, a_collector);
			
			if (settings->debugLogging && player) {
				float healthAfterHit = player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
				logger::info("[MISSILE-COLLISION] Passed to original handler. Health after: {:.1f} (diff: {:.1f})", 
					healthAfterHit, healthBefore - healthAfterHit);
			}
		}

		static void Install()
		{
			REL::Relocation<std::uintptr_t> arrowVtbl{ RE::VTABLE_ArrowProjectile[0] };
			REL::Relocation<std::uintptr_t> missileVtbl{ RE::VTABLE_MissileProjectile[0] };
			
			_arrowCollision = arrowVtbl.write_vfunc(190, OnArrowCollision);
			_missileCollision = missileVtbl.write_vfunc(190, OnMissileCollision);
			
			logger::info("Hooked ArrowProjectile collision at vtable index 190");
			logger::info("Hooked MissileProjectile collision at vtable index 190");
		}

		static inline REL::Relocation<decltype(OnArrowCollision)> _arrowCollision;
		static inline REL::Relocation<decltype(OnMissileCollision)> _missileCollision;
	};

	// Event handler for projectile hit logging
	class HitEventHandler : public RE::BSTEventSink<RE::TESHitEvent>
	{
	public:
		static HitEventHandler* GetSingleton()
		{
			static HitEventHandler singleton;
			return &singleton;
		}

		RE::BSEventNotifyControl ProcessEvent(
			const RE::TESHitEvent* a_event,
			RE::BSTEventSource<RE::TESHitEvent>*) override
		{
			if (!a_event) {
				return RE::BSEventNotifyControl::kContinue;
			}

			auto* settings = Settings::GetSingleton();
			if (!settings->debugLogging && !settings->debugOnScreen) {
				return RE::BSEventNotifyControl::kContinue;
			}

			auto* target = a_event->target.get();
			if (!target || !target->IsPlayerRef()) {
				return RE::BSEventNotifyControl::kContinue;
			}

			if (a_event->projectile == 0) {
				return RE::BSEventNotifyControl::kContinue;
			}

			std::string aggressorName = "Unknown";
			auto* aggressor = a_event->cause.get();
			if (aggressor) {
				aggressorName = aggressor->GetName();
				if (aggressorName.empty()) {
					aggressorName = fmt::format("RefID:{:08X}", aggressor->GetFormID());
				}
			}

			std::string weaponName = "Unknown";
			if (a_event->source) {
				auto* sourceForm = RE::TESForm::LookupByID(a_event->source);
				if (sourceForm) {
					weaponName = sourceForm->GetName();
					if (weaponName.empty()) {
						weaponName = fmt::format("FormID:{:08X}", a_event->source);
					}
				}
			}

			auto* player = RE::PlayerCharacter::GetSingleton();
			bool isBlocking = player && player->IsBlocking();
			float currentHealth = player ? player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth) : 0.0f;

			DebugMessage(fmt::format("[HIT-EVENT] Projectile {:08X} from {} (weapon: {}) - Blocking: {} - Health: {:.1f}", 
				a_event->projectile, aggressorName, weaponName, isBlocking ? "Yes" : "No", currentHealth));

			return RE::BSEventNotifyControl::kContinue;
		}

	private:
		HitEventHandler() = default;
		~HitEventHandler() = default;
		HitEventHandler(const HitEventHandler&) = delete;
		HitEventHandler(HitEventHandler&&) = delete;
		HitEventHandler& operator=(const HitEventHandler&) = delete;
		HitEventHandler& operator=(HitEventHandler&&) = delete;
	};

	// Input event handler to track block key presses for timed block detection
	class InputEventHandler : public RE::BSTEventSink<RE::InputEvent*>
	{
	public:
		static InputEventHandler* GetSingleton()
		{
			static InputEventHandler singleton;
			return &singleton;
		}

		RE::BSEventNotifyControl ProcessEvent(
			RE::InputEvent* const* a_event,
			RE::BSTEventSource<RE::InputEvent*>*) override
		{
			if (!a_event) {
				return RE::BSEventNotifyControl::kContinue;
			}

			// Only process if TimedBlock mod is NOT loaded (we use INI-based detection)
			if (TimedBlockIntegration::timedBlockModLoaded) {
				return RE::BSEventNotifyControl::kContinue;
			}

			auto* controlMap = RE::ControlMap::GetSingleton();
			if (!controlMap) {
				return RE::BSEventNotifyControl::kContinue;
			}

			for (auto* event = *a_event; event; event = event->next) {
				if (event->eventType != RE::INPUT_EVENT_TYPE::kButton) {
					continue;
				}

				auto* buttonEvent = static_cast<RE::ButtonEvent*>(event);
				if (!buttonEvent) {
					continue;
				}

				// Check if this is the block key
				auto userEvent = controlMap->GetMappedKey("Block", buttonEvent->device.get());
				if (userEvent == buttonEvent->GetIDCode()) {
					if (buttonEvent->IsDown() || buttonEvent->IsPressed()) {
						TimedBlockIntegration::OnBlockKeyPressed();
					} else if (buttonEvent->IsUp()) {
						TimedBlockIntegration::OnBlockKeyReleased();
					}
				}
			}

			return RE::BSEventNotifyControl::kContinue;
		}

	private:
		InputEventHandler() = default;
		~InputEventHandler() = default;
		InputEventHandler(const InputEventHandler&) = delete;
		InputEventHandler(InputEventHandler&&) = delete;
		InputEventHandler& operator=(const InputEventHandler&) = delete;
		InputEventHandler& operator=(InputEventHandler&&) = delete;
	};

	// Frame update hook to clear processed projectiles each frame
	class FrameUpdateHandler
	{
	public:
		static void Install()
		{
			// Register for frame updates to clear processed projectiles
			SKSE::GetTaskInterface()->AddTask([]() {
				ProcessedProjectiles::ClearProcessed();
			});
		}
	};

	void Install()
	{
		logger::info("Installing hooks...");
		
		// Initialize spark effect (check for Valhalla Combat effects)
		SparkEffect::Initialize();
		
		// Initialize TimedBlock integration
		TimedBlockIntegration::Initialize();
		
		// Register for hit events
		auto* eventSource = RE::ScriptEventSourceHolder::GetSingleton();
		if (eventSource) {
			eventSource->AddEventSink(HitEventHandler::GetSingleton());
			logger::info("Registered for hit events");
		}

		// Register for input events (for INI-based timed block detection)
		auto* inputEventSource = RE::BSInputDeviceManager::GetSingleton();
		if (inputEventSource && !TimedBlockIntegration::timedBlockModLoaded) {
			inputEventSource->AddEventSink(InputEventHandler::GetSingleton());
			logger::info("Registered for input events (INI-based timed block)");
		}

		// Install projectile collision hooks
		Hook_OnProjectileCollision::Install();
		
		logger::info("Hooks installed successfully");
		logger::info("Projectile blocking enabled");
		if (TimedBlockIntegration::timedBlockModLoaded) {
			logger::info("TimedBlock mod detected - using its timed block window");
		} else {
			auto* settings = Settings::GetSingleton();
			if (settings->enableTimedBlock) {
				logger::info("Using INI-based timed block (window: {:.0f}ms)", settings->timedBlockWindowMs);
			} else {
				logger::info("Timed block disabled - projectiles will only bounce, not reflect");
			}
		}
	}
}
