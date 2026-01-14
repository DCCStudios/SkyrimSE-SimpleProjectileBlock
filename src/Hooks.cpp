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
			// Optimize: Check size before acquiring lock (lock-free read)
			// This is safe because we're only checking size, not modifying
			if (processedThisFrame.size() >= MAX_TRACKED_PROJECTILES) {
				std::lock_guard<std::mutex> lock(mutex);
				// Double-check after acquiring lock
				if (processedThisFrame.size() >= MAX_TRACKED_PROJECTILES) {
					processedThisFrame.clear();
				}
			}
			
			// Minimize lock scope - only lock for the actual check/insert
			{
				std::lock_guard<std::mutex> lock(mutex);
				if (processedThisFrame.contains(a_projectileID)) {
					return false;  // Already processed
				}
				processedThisFrame.insert(a_projectileID);
			}
			return true;  // First time processing
		}
		
		void ClearProcessed()
		{
			std::lock_guard<std::mutex> lock(mutex);
			processedThisFrame.clear();
		}
	}

	// Track blocked projectiles to prevent hit events from firing
	namespace BlockedProjectiles
	{
		inline static std::unordered_set<RE::FormID> blockedProjectiles;
		inline static std::mutex mutex;
		inline static constexpr size_t MAX_TRACKED_PROJECTILES = 64;
		
		void MarkAsBlocked(RE::FormID a_projectileID)
		{
			// Optimize: Check size before acquiring lock (lock-free read)
			if (blockedProjectiles.size() >= MAX_TRACKED_PROJECTILES) {
				std::lock_guard<std::mutex> lock(mutex);
				// Double-check after acquiring lock
				if (blockedProjectiles.size() >= MAX_TRACKED_PROJECTILES) {
					blockedProjectiles.clear();
				}
			}
			
			// Minimize lock scope
			{
				std::lock_guard<std::mutex> lock(mutex);
				blockedProjectiles.insert(a_projectileID);
			}
		}
		
		bool IsBlocked(RE::FormID a_projectileID)
		{
			// Minimize lock scope - only lock for the actual lookup
			std::lock_guard<std::mutex> lock(mutex);
			return blockedProjectiles.contains(a_projectileID);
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

	// SparkLocalizer - Precise spark positioning based on MaxsuBlockSpark
	// Simplified version that works without bhkRigidBodyT (not available in all CommonLib versions)
	namespace SparkLocalizer
	{
		// Matrix inversion for coordinate transformation
		template <typename T>
		struct matrix_size;

		template <typename T, size_t N>
		struct matrix_size<T[N][N]>
		{
			typedef T type;
			static size_t const value = N;
		};

		template <typename Array>
		static bool InverseMatrix(Array& out, Array const& in_)
		{
			typedef typename matrix_size<Array>::type type;
			size_t const n = matrix_size<Array>::value;
			Array in;
			
			// Copy input and initialize output as identity
			for (size_t i = 0; i != n; ++i) {
				for (size_t j = 0; j != n; ++j) {
					in[i][j] = in_[i][j];
					out[i][j] = 0;
				}
				out[i][i] = 1;
			}

			for (size_t c = 0; c != n; ++c) {
				// Find pivot for better numerical stability
				size_t rr = 0;
				type maximum = 0;
				for (size_t r = c; r != n; ++r) {
					type const tmp = std::abs(in[r][c]);
					if (tmp > maximum) {
						maximum = tmp;
						rr = r;
					}
				}
				if (maximum == 0)
					return false;  // Singular matrix

				// Swap rows
				for (size_t i = c; i != n; ++i) std::swap(in[c][i], in[rr][i]);
				for (size_t i = 0; i != n; ++i) std::swap(out[c][i], out[rr][i]);

				// Normalize
				for (size_t i = c + 1; i != n; ++i) {
					out[c][i] /= in[c][c];
				}
				for (size_t i = 0; i != n; ++i) {
					out[c][i] /= in[c][c];
				}

				// Eliminate
				in[c][c] = 0;
				for (size_t r = 0; r != n; ++r) {
					for (size_t i = 0; i != n; ++i) {
						in[r][i] += in[c][i] * -in[r][c];
						out[r][i] += out[c][i] * -in[r][c];
					}
				}
			}

			return true;
		}

		// Get precise spark position on shield by projecting hit position onto shield surface
		// Uses simpler geometry-based approach that works across CommonLib versions
		// Phase 2: Added debugLogging parameter to avoid string operations when disabled
		bool GetShieldSparkPos(const RE::NiPoint3& hitPos, RE::NiAVObject* shieldNode, RE::NiPoint3& result, bool debugLogging = false)
		{
			if (!shieldNode)
				return false;

			// Use worldBound as the shield shape approximation
			RE::NiPoint3 centerPos = shieldNode->worldBound.center;
			float radius = shieldNode->worldBound.radius;
			
			if (radius <= 0.0f) {
				if (debugLogging) {
					logger::debug("[SparkLocalizer] Invalid shield bounds");
				}
				return false;
			}

			const auto& matrix = shieldNode->world.rotate;
			
			// Phase 2: Optimize matrix inversion - check if matrix is close to identity
			// If it is, we can skip inversion and use simpler math
			bool isIdentity = true;
			for (int i = 0; i < 3 && isIdentity; ++i) {
				for (int j = 0; j < 3 && isIdentity; ++j) {
					float expected = (i == j) ? 1.0f : 0.0f;
					if (std::abs(matrix.entry[i][j] - expected) > 0.01f) {
						isIdentity = false;
					}
				}
			}
			
			RE::NiPoint3 localVector;
			if (isIdentity) {
				// Phase 2: Skip inversion for identity matrix
				localVector = hitPos - centerPos;
			} else {
				RE::NiMatrix3 invMatrix;
				if (!InverseMatrix(invMatrix.entry, matrix.entry)) {
					if (debugLogging) {
						logger::debug("[SparkLocalizer] Matrix inversion failed");
					}
					return false;
				}
				// Transform hit position to shield's local space
				localVector = invMatrix * (hitPos - centerPos);
			}

			// Estimate shield extents based on worldBound radius
			// Shields are typically taller than wide, so we use different multipliers
			float y_extent = radius * 0.5f;  // Width (horizontal)
			float z_extent = radius * 0.8f;  // Height (vertical)

			// Clamp the local position to shield bounds and project to front edge
			float clampedY = std::clamp(localVector.y, -y_extent * shieldNode->world.scale, y_extent * shieldNode->world.scale);
			float clampedZ = std::clamp(localVector.z, -z_extent * shieldNode->world.scale, z_extent * shieldNode->world.scale);
			
			// Position spark at the front face of the shield
			if (isIdentity) {
				// Phase 2: Simplified calculation for identity matrix
				result = centerPos + RE::NiPoint3(
					-radius * 0.3f * shieldNode->world.scale,
					clampedY,
					clampedZ
				);
			} else {
				result = centerPos + matrix * RE::NiPoint3(
					-radius * 0.3f * shieldNode->world.scale,  // Slightly in front of shield center
					clampedY,
					clampedZ
				);
			}

			if (debugLogging) {
				logger::debug("[SparkLocalizer] Calculated shield spark pos: ({:.0f}, {:.0f}, {:.0f})", result.x, result.y, result.z);
			}
			return true;
		}
	}

	// Random number generation for VFX variation and skill-based chance
	namespace RNG
	{
		inline static std::random_device rd;
		inline static std::mt19937 gen(rd());
		
		float GetRandom(float a_min = 0.0f, float a_max = 100.0f)
		{
			std::uniform_real_distribution<float> dist(a_min, a_max);
			return dist(gen);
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

	// Enhanced VFX system inspired by Strike Obstruction Systems
	void PlayEnhancedBlockVFX(RE::Actor* a_actor, BlockResult a_result, bool a_isMagic = false)
	{
		auto* settings = Settings::GetSingleton();

		// Check VFX settings
		if (a_isMagic && !settings->enableMagicBlockVFX) {
			if (settings->debugLogging) {
				logger::debug("[ENHANCED-VFX] Magic block VFX disabled");
			}
			return;
		}
		if (!a_isMagic && !settings->enableBlockVFX) {
			if (settings->debugLogging) {
				logger::debug("[ENHANCED-VFX] Block VFX disabled");
			}
			return;
		}

		if (!a_actor) {
			if (settings->debugLogging) {
				logger::debug("[ENHANCED-VFX] No actor");
			}
			return;
		}

		if (!a_actor->Get3D()) {
			if (settings->debugLogging) {
				logger::debug("[ENHANCED-VFX] Actor has no 3D");
			}
			return;
		}

		// Get cell for spawning effects
		auto* cell = a_actor->GetParentCell();
		if (!cell) {
			if (settings->debugLogging) {
				logger::debug("[ENHANCED-VFX] No parent cell");
			}
			return;
		}

		// Check if player is in first person
		auto* player = a_actor->As<RE::PlayerCharacter>();
		auto* camera = RE::PlayerCamera::GetSingleton();
		bool isFirstPerson = player && camera && camera->IsInFirstPerson();

		// Get actor properties
		float actorHeight = a_actor->GetHeight();
		float actorScale = a_actor->GetScale();
		float actorZ = a_actor->GetAngleZ();

		// Determine shield usage (like SOS)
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

		RE::NiPoint3 effectPos;
		float effectZOffset;

		// Camera-relative positioning like SOS
		if (settings->useCameraRelativeVFX) {
			int cameraState = isFirstPerson ? 0 : 1; // 0 = first person, 1 = third person

			if (cameraState == 0 || !player) { // First person or NPC
				effectZOffset = settings->vfxHeightOffset * actorScale * 0.7f;
			} else { // Third person
				effectZOffset = settings->vfxHeightOffset;
			}

			// Create marker at effect position (SOS-style)
			RE::NiPoint3 markerPos = a_actor->GetPosition();
			markerPos.x += settings->vfxOffsetDistance * std::sin(actorZ);
			markerPos.y += settings->vfxOffsetDistance * std::cos(actorZ);
			markerPos.z += effectZOffset;

			// Adjust for camera angle in first person (SOS logic)
			if (cameraState == 0 && player) {
				float angleX = a_actor->GetAngleX();
				if (angleX >= 0.0f) {
					markerPos.z += settings->vfxHeightOffset * actorScale * std::cos(angleX);
				} else {
					markerPos.z += settings->vfxHeightOffset * actorScale * (1.0f + (1.0f - std::cos(angleX)));
				}
			}

			effectPos = markerPos;
		} else {
			// Fallback to simple positioning
			effectPos = a_actor->GetPosition();
			effectPos.z += settings->vfxHeightOffset;
		}

		// Spawn effect based on explosion index (SOS-style)
		if (settings->vfxExplosionIndex < 11) {
			// Use explosion effects (0-10)
			// Note: In a real implementation, we'd need to load explosion forms
			// For now, we'll use our existing spark system as fallback
			if (settings->debugLogging) {
				logger::info("[ENHANCED-VFX] Would spawn explosion index {} at ({:.0f}, {:.0f}, {:.0f})",
					settings->vfxExplosionIndex, effectPos.x, effectPos.y, effectPos.z);
			}

			// Fallback: use our spark system
			const char* sparkModel = usingShield ? SparkEffect::GetShieldSparkModel() : SparkEffect::GetWeaponSparkModel();

			RE::NiPoint3 sparkPos = effectPos;
			RE::NiMatrix3 sparkRotation;
			sparkRotation.SetEulerAnglesXYZ(0, 0, 0);
			float sparkScale = 1.5f;

			Offset::PlaceParticleEffect(cell, 0.0f, sparkModel, sparkRotation, sparkPos, sparkScale, 4U, nullptr);

		} else {
			// Use impact effect on equipment (index 11)
			if (bipedSlot != RE::BIPED_OBJECT::kNone) {
				// Find the equipment node
				auto biped = a_actor->GetCurrentBiped();
				if (biped) {
					auto blockNode = biped->objects[bipedSlot].partClone;
					if (blockNode && blockNode.get()) {
						// In SOS, this would play an impact effect on the equipment node
						// For now, we'll place a spark at the equipment position
						RE::NiPoint3 equipmentPos = blockNode->worldBound.center;

						const char* sparkModel = usingShield ? SparkEffect::GetShieldSparkModel() : SparkEffect::GetWeaponSparkModel();
						RE::NiMatrix3 sparkRotation = blockNode->world.rotate;
						float sparkScale = 1.2f;

						Offset::PlaceParticleEffect(cell, 0.0f, sparkModel, sparkRotation, equipmentPos, sparkScale, 4U, blockNode.get());

						if (settings->debugLogging) {
							logger::info("[ENHANCED-VFX] Impact effect on {} at ({:.0f}, {:.0f}, {:.0f})",
								usingShield ? "shield" : "weapon", equipmentPos.x, equipmentPos.y, equipmentPos.z);
						}
					}
				}
			}
		}
	}

	// Play spark effect at blocking equipment using Maxsu's approach with precise positioning
	void PlayBlockSpark(RE::Actor* a_actor, const RE::NiPoint3& a_projectilePos, bool a_isMagic = false)
	{
		// Phase 1: Cache singleton pointer at start
		auto* settings = Settings::GetSingleton();
		
		// Check VFX settings
		if (a_isMagic && !settings->enableMagicBlockVFX) {
			if (settings->debugLogging) {
				logger::debug("[VFX] Magic block VFX disabled");
			}
			return;
		}
		if (!a_isMagic && !settings->enableBlockVFX) {
			if (settings->debugLogging) {
				logger::debug("[VFX] Block VFX disabled");
			}
			return;
		}
		
		if (!a_actor) {
			if (settings->debugLogging) {
				logger::debug("[VFX] No actor");
			}
			return;
		}
		
		if (!a_actor->Get3D()) {
			if (settings->debugLogging) {
				logger::debug("[VFX] Actor has no 3D");
			}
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
			if (settings->debugLogging) {
				logger::debug("[VFX] No parent cell");
			}
			return;
		}

		// Select appropriate spark model
		const char* sparkModel = usingShield ? SparkEffect::GetShieldSparkModel() : SparkEffect::GetWeaponSparkModel();
		
		RE::NiPoint3 sparkPos;
		RE::NiMatrix3 sparkRotation;
		float sparkScale = 1.0f;
		RE::NiAVObject* targetNode = nullptr;

		// Check if player is in first person
		// Phase 1: Cache singleton pointer
		auto* player = a_actor->As<RE::PlayerCharacter>();
		auto* camera = RE::PlayerCamera::GetSingleton();
		bool isFirstPerson = player && camera && camera->IsInFirstPerson();
		
		if (isFirstPerson) {
			// First person: Position spark in front of the player's view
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
				
				if (settings->debugLogging) {
					logger::debug("[VFX] First person spark at ({:.0f}, {:.0f}, {:.0f})", sparkPos.x, sparkPos.y, sparkPos.z);
				}
			} else {
				// Fallback to actor position
				sparkPos = a_actor->GetPosition();
				sparkPos.z += 100.0f;
				sparkRotation.SetEulerAnglesXYZ(0, 0, 0);
				sparkScale = 1.5f;
				if (settings->debugLogging) {
					logger::debug("[VFX] First person fallback spark");
				}
			}
		} else {
			// Third person: Use precise positioning based on projectile hit location
			bool foundPrecisePos = false;
			
			if (bipedSlot != RE::BIPED_OBJECT::kNone) {
				auto biped = a_actor->GetCurrentBiped();
				if (biped) {
					auto blockNode = biped->objects[bipedSlot].partClone;
					if (blockNode && blockNode.get()) {
						targetNode = blockNode.get();
						sparkRotation = blockNode->world.rotate;
						sparkScale = 1.0f;
						
						// Try precise shield positioning using SparkLocalizer
						if (usingShield && leftEquip && leftEquip->IsArmor()) {
							if (SparkLocalizer::GetShieldSparkPos(a_projectilePos, blockNode.get(), sparkPos, settings->debugLogging)) {
								foundPrecisePos = true;
								if (settings->debugLogging) {
									logger::debug("[VFX] Precise shield spark at ({:.0f}, {:.0f}, {:.0f})", 
										sparkPos.x, sparkPos.y, sparkPos.z);
								}
							}
						}
						
						// For weapons, use projectile position projected onto weapon
						if (!foundPrecisePos) {
							// Use projectile position as base, but clamp to near the weapon
							RE::NiPoint3 weaponCenter = blockNode->worldBound.center;
							float weaponRadius = blockNode->worldBound.radius;
							
							// Direction from weapon to projectile
							RE::NiPoint3 toProjectile = a_projectilePos - weaponCenter;
							float distance = toProjectile.Length();
							
							if (distance > 0.0f && distance < weaponRadius * 3.0f) {
								// Clamp to weapon bounds
								toProjectile.Unitize();
								sparkPos = weaponCenter + toProjectile * std::min(distance, weaponRadius);
								foundPrecisePos = true;
								if (settings->debugLogging) {
									logger::debug("[VFX] Weapon spark near projectile impact at ({:.0f}, {:.0f}, {:.0f})", 
										sparkPos.x, sparkPos.y, sparkPos.z);
								}
							} else {
								// Fallback: use weapon center
								sparkPos = weaponCenter;
								foundPrecisePos = true;
								if (settings->debugLogging) {
									logger::debug("[VFX] Weapon spark at center ({:.0f}, {:.0f}, {:.0f})", 
										sparkPos.x, sparkPos.y, sparkPos.z);
								}
							}
						}
					}
				}
			}
			
		// Fallback: position at actor's chest height
		if (!foundPrecisePos) {
			sparkPos = a_actor->GetPosition();
			sparkPos.z += 100.0f;  // Chest height
			sparkRotation.SetEulerAnglesXYZ(0, 0, 0);
			sparkScale = 1.2f;
			targetNode = nullptr;
			if (settings->debugLogging) {
				logger::debug("[VFX] Third person fallback spark at actor position");
			}
		}
	}
	
	// Triple the scale for more visible sparks
	sparkScale *= 2.5f;
	
	// Phase 2: Make triple sparks conditional based on setting
	// Phase 1: Only log if debug logging is enabled
	if (settings->debugLogging) {
		logger::info("[VFX] Playing spark effects: model={}, pos=({:.0f},{:.0f},{:.0f}), scale={:.1f}", 
			sparkModel, sparkPos.x, sparkPos.y, sparkPos.z, sparkScale);
	}
	
	// Main spark at exact position
	Offset::PlaceParticleEffect(cell, 0.0f, sparkModel, sparkRotation, sparkPos, sparkScale, 4U, targetNode);
	
	// Phase 2: Spawn additional sparks only if enabled
	if (settings->enableTripleSparks) {
		// Phase 3: Pre-generate random offsets to reduce RNG calls
		float offset1X = RNG::GetRandom(-10.0f, 10.0f);
		float offset1Y = RNG::GetRandom(-10.0f, 10.0f);
		float offset1Z = RNG::GetRandom(-5.0f, 10.0f);
		float offset2X = RNG::GetRandom(-10.0f, 10.0f);
		float offset2Y = RNG::GetRandom(-10.0f, 10.0f);
		float offset2Z = RNG::GetRandom(-10.0f, 5.0f);
		
		// Second spark slightly offset
		RE::NiPoint3 sparkPos2 = sparkPos;
		sparkPos2.x += offset1X;
		sparkPos2.y += offset1Y;
		sparkPos2.z += offset1Z;
		Offset::PlaceParticleEffect(cell, 0.0f, sparkModel, sparkRotation, sparkPos2, sparkScale * 0.8f, 4U, targetNode);
		
		// Third spark with different offset
		RE::NiPoint3 sparkPos3 = sparkPos;
		sparkPos3.x += offset2X;
		sparkPos3.y += offset2Y;
		sparkPos3.z += offset2Z;
		Offset::PlaceParticleEffect(cell, 0.0f, sparkModel, sparkRotation, sparkPos3, sparkScale * 0.6f, 4U, targetNode);
	}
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

	// Prevent stagger on blocked projectiles (unless out of stamina)
	void PreventStaggerOnBlock(RE::Actor* a_blocker)
	{
		if (!a_blocker) {
			return;
		}

		// Check if player has enough stamina - if not, allow stagger (guard break)
		float currentStamina = a_blocker->AsActorValueOwner()->GetActorValue(RE::ActorValue::kStamina);
		if (currentStamina <= 0.0f) {
			// Phase 1: Only log if debug logging is enabled
			if (Settings::GetSingleton()->debugLogging) {
				logger::debug("[STAGGER] Player out of stamina - allowing stagger (guard break)");
			}
			return;  // Allow stagger when out of stamina
		}

		// Prevent stagger by clearing stagger graph variables
		a_blocker->SetGraphVariableBool("IsStaggering", false);
		a_blocker->SetGraphVariableBool("IsRecoiling", false);
		a_blocker->SetGraphVariableBool("IsBlockHit", false);
		a_blocker->SetGraphVariableFloat("staggerMagnitude", 0.0f);

		// Send animation events to interrupt any stagger
		a_blocker->NotifyAnimationGraph("staggerStop");
		a_blocker->NotifyAnimationGraph("BlockHitEnd");

		// Phase 1: Only log if debug logging is enabled
		if (Settings::GetSingleton()->debugLogging) {
			logger::debug("[STAGGER] Prevented stagger on blocked projectile (stamina: {:.1f})", currentStamina);
		}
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

	// Deflect projectile - matches Valhalla Combat's approach
	// If shooter exists and is loaded, retarget at them. Otherwise, just reflect.
	void DeflectProjectile(RE::Projectile* a_projectile, RE::Actor* a_deflector, RE::hkpCollidable* a_projectileCollidable, float a_damageMultiplier = 1.0f)
	{
		if (!a_projectile || !a_deflector) {
			return;
		}

		auto& runtimeData = a_projectile->GetProjectileRuntimeData();
		
		// Apply damage multiplier to reflected projectile
		if (a_damageMultiplier != 1.0f) {
			runtimeData.weaponDamage *= a_damageMultiplier;
			// Phase 1: Only log if debug logging is enabled
			if (Settings::GetSingleton()->debugLogging) {
				logger::info("[REFLECT] Applied damage multiplier: {:.0f}% (new damage: {:.1f})", 
					a_damageMultiplier * 100.0f, runtimeData.weaponDamage);
			}
		}

		// Check if original shooter exists and is loaded BEFORE resetting owner (Valhalla Combat pattern)
		RE::TESObjectREFR* shooter = nullptr;
		if (runtimeData.shooter && runtimeData.shooter.get()) {
			shooter = runtimeData.shooter.get().get();
		}

		// Reset projectile owner (Valhalla Combat pattern)
		ResetProjectileOwner(a_projectile, a_deflector, a_projectileCollidable);

		if (shooter && shooter->Is3DLoaded()) {
			// Retarget at original shooter (Valhalla Combat's RetargetProjectile approach)
			// For now, use simple reflection - full retargeting with PredictAimProjectile would be more complex
			// but this matches the basic behavior
			runtimeData.linearVelocity *= -1.f;
			// Phase 1: Only log if debug logging is enabled
			if (Settings::GetSingleton()->debugLogging) {
				logger::info("[REFLECT] Retargeting at shooter: {:08X}", shooter->GetFormID());
			}
		} else {
			// No shooter or not loaded - just reflect back
			runtimeData.linearVelocity *= -1.f;
			// Phase 1: Only log if debug logging is enabled
			if (Settings::GetSingleton()->debugLogging) {
				logger::info("[REFLECT] Reflecting projectile (no valid shooter)");
			}
		}

		// Update projectile rotation to match new velocity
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

	// Calculate block chance based on skill
	float CalculateBlockChance(RE::Actor* a_actor)
	{
		auto* settings = Settings::GetSingleton();
		
		if (!settings->useSkillBasedChance) {
			return 100.0f;  // Always block if skill-based chance is disabled
		}
		
		if (!a_actor) {
			return settings->baseBlockChance;
		}
		
		// Get block skill (0-100+)
		float blockSkill = a_actor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kBlock);
		blockSkill = std::clamp(blockSkill, 0.0f, 100.0f);
		
		// Linear interpolation between base and max chance
		float skillRatio = blockSkill / 100.0f;
		float chance = settings->baseBlockChance + (settings->maxBlockChance - settings->baseBlockChance) * skillRatio;
		
		return std::clamp(chance, 0.0f, 100.0f);
	}
	
	// Check if the block succeeds based on chance
	bool RollBlockSuccess(RE::Actor* a_actor, bool a_isTimedBlock)
	{
		auto* settings = Settings::GetSingleton();
		
		// Timed blocks ALWAYS succeed
		if (a_isTimedBlock) {
			if (settings->debugLogging) {
				logger::info("[BLOCK-CHANCE] Timed block - 100% success");
			}
			return true;
		}
		
		float chance = CalculateBlockChance(a_actor);
		float roll = RNG::GetRandom();
		bool success = roll <= chance;
		
		if (settings->debugLogging) {
			logger::info("[BLOCK-CHANCE] Skill-based roll: {:.1f}% chance, rolled {:.1f}, {}", 
				chance, roll, success ? "SUCCESS" : "FAILED");
		}
		
		if (settings->debugOnScreen && !success) {
			RE::DebugNotification(fmt::format("Block failed! ({:.0f}% chance)", chance).c_str());
		}
		
		return success;
	}

	// Process projectile block
	bool ProcessProjectileBlock(RE::Actor* a_blocker, RE::Projectile* a_projectile, RE::hkpCollidable* a_projectileCollidable)
	{
		// Phase 1: Cache singleton pointer at start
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

		// Phase 1: Only log health if debug logging is enabled
		float healthBefore = 0.0f;
		if (settings->debugLogging) {
			healthBefore = a_blocker->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
			logger::info("[HEALTH-CHECK] Before block - Health: {:.1f}", healthBefore);
		}

		if (!a_blocker->IsBlocking()) {
			return false;
		}
		
		// Check if projectile is within blocking angle (widened to catch leg hits etc)
		if (!IsInBlockAngle(a_blocker, a_projectile)) {
			return false;
		}

		// Phase 2: Cache equipment data at start to avoid repeated calls
		auto* equippedLeft = a_blocker->GetEquippedObject(true);
		auto* equippedRight = a_blocker->GetEquippedObject(false);
		// Note: GetCurrentBiped() returns a smart pointer, so we'll call it when needed instead of caching
		
		if (settings->requireShield) {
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
		
		// Skill-based blocking chance check (timed blocks always succeed)
		if (!RollBlockSuccess(a_blocker, isTimedBlock)) {
			// Block failed - let the projectile hit
			if (settings->debugLogging) {
				logger::info("[BLOCK] Skill-based block FAILED - projectile will hit");
			}
			return false;
		}
		
		// Track if we should let the impact happen (for Core Impact Framework)
		bool letImpactHappen = false;
		bool reflected = false;
		
		if (isArrow) {
			projectileType = isBolt ? "Bolt" : "Arrow";
			resourceCost = originalDamage * settings->projectileStaminaCostPercent;

			// Timed blocks cost less stamina
			if (isTimedBlock) {
				resourceCost *= 0.25f;
			}

			if (settings->projectileDrainsMagicka) {
				DrainMagicka(a_blocker, resourceCost);
			} else {
				DrainStamina(a_blocker, resourceCost);
			}

			if (isTimedBlock && settings->reflectArrows) {
				// TIMED BLOCK: Deflect back at shooter with damage multiplier (Valhalla Combat method)
				blockType = "TIMED BLOCK (REFLECT)";
				DeflectProjectile(a_projectile, a_blocker, a_projectileCollidable, settings->reflectedDamageMultiplier);
				reflected = true;
			} else {
				// REGULAR BLOCK or reflection disabled
				blockType = isTimedBlock ? "TIMED BLOCK" : "BLOCK";

				if (settings->useCoreImpactFramework) {
					// For projectiles, reduce damage based on projectileDamageReduction setting
					auto& runtimeData = a_projectile->GetProjectileRuntimeData();
					float reducedDamage = originalDamage * (1.0f - settings->projectileDamageReduction);
					runtimeData.weaponDamage = reducedDamage;
					letImpactHappen = true;
					if (settings->debugLogging) {
						logger::info("[BLOCK] Core Impact Framework mode - reduced projectile damage from {:.1f} to {:.1f}",
							originalDamage, reducedDamage);
					}
				} else {
					// Destroy the projectile (legacy mode)
					Offset::destroyProjectile(a_projectile);
				}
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
				// TIMED BLOCK with magic reflection: Deflect back at caster (Valhalla Combat method)
				blockType = "TIMED BLOCK (REFLECT)";
				DeflectProjectile(a_projectile, a_blocker, a_projectileCollidable, settings->reflectedDamageMultiplier);
				reflected = true;
			} else {
				// REGULAR BLOCK or reflection disabled
				blockType = isTimedBlock ? "TIMED BLOCK" : "BLOCK";
				
				if (settings->useCoreImpactFramework) {
					// For magic, reduce damage based on magicDamageReduction setting
					auto& runtimeData = a_projectile->GetProjectileRuntimeData();
					float reducedDamage = originalDamage * (1.0f - settings->magicDamageReduction);
					runtimeData.weaponDamage = reducedDamage;
					letImpactHappen = true;
					if (settings->debugLogging) {
						logger::info("[BLOCK] Core Impact Framework mode - reduced magic damage from {:.1f} to {:.1f}", 
							originalDamage, reducedDamage);
					}
				} else {
					// Destroy the projectile (legacy mode)
					Offset::destroyProjectile(a_projectile);
				}
			}
		}

		// Play block animation
		a_blocker->NotifyAnimationGraph("BlockHitStart");

		// Prevent stagger on blocked projectiles (unless out of stamina)
		PreventStaggerOnBlock(a_blocker);

		// Get projectile position for precise spark placement
		RE::NiPoint3 projectilePos = a_projectile->GetPosition();

		// Play impact VFX and sound (only if NOT using Core Impact Framework mode)
		// When using CIF mode, the game's impact system will handle VFX
		if (!settings->useCoreImpactFramework || reflected) {
			// Use magic VFX for arrows/bolts as well
			PlayBlockSpark(a_blocker, projectilePos, isMissile || isArrow);
			PlayBlockSound(a_blocker);
		}

		// Phase 1: Only log health if debug logging is enabled
		if (settings->debugLogging) {
			float healthAfter = a_blocker->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
			logger::info("[HEALTH-CHECK] After block - Health: {:.1f} (Before: {:.1f}, Diff: {:.1f})", 
				healthAfter, healthBefore, healthBefore - healthAfter);
		}

		// Mark projectile as blocked to prevent hit events from firing
		BlockedProjectiles::MarkAsBlocked(a_projectile->GetFormID());

		// Show notification and log
		if (settings->showBlockNotification) {
			RE::DebugNotification(fmt::format("{}ed {}!", blockType, projectileType).c_str());
		}
		
		// Phase 1: Only log if debug logging is enabled
		if (settings->debugLogging) {
			logger::info("[{}] {} - OrigDmg:{:.1f} StaCost:{:.1f} CIF:{}", 
				blockType, projectileType, originalDamage, resourceCost, 
				letImpactHappen ? "yes" : "no");
		}

		// Return false if we want to let the impact happen (Core Impact Framework mode)
		// Return true to skip the impact (legacy mode or reflection)
		return !letImpactHappen;
	}

	// Hook for projectile collision - using Valhalla Combat's method
	class Hook_OnProjectileCollision
	{
	public:
		// Check if hit should be ignored (projectile was blocked)
		// Matches Valhalla Combat's shouldIgnoreHit pattern
		static bool ShouldIgnoreHit(RE::Projectile* a_projectile, RE::hkpAllCdPointCollector* a_collector)
		{
			if (!a_collector) {
				return false;
			}

			for (auto& hit : a_collector->hits) {
				auto* refrA = RE::TESHavokUtilities::FindCollidableRef(*hit.rootCollidableA);
				auto* refrB = RE::TESHavokUtilities::FindCollidableRef(*hit.rootCollidableB);
				
				// Check both collidables - Valhalla Combat pattern
				if (refrA && refrA->formType == RE::FormType::ActorCharacter) {
					if (ProcessProjectileBlock(refrA->As<RE::Actor>(), a_projectile, 
						const_cast<RE::hkpCollidable*>(hit.rootCollidableB))) {
						return true;
					}
				}
				if (refrB && refrB->formType == RE::FormType::ActorCharacter) {
					if (ProcessProjectileBlock(refrB->As<RE::Actor>(), a_projectile, 
						const_cast<RE::hkpCollidable*>(hit.rootCollidableA))) {
						return true;
					}
				}
			}
			
			return false;
		}

		// Arrow collision handler - matches Valhalla Combat pattern
		static void OnArrowCollision(RE::Projectile* a_this, RE::hkpAllCdPointCollector* a_collector)
		{
			// Phase 1: Cache singleton pointers at start
			auto* settings = Settings::GetSingleton();
			auto* player = RE::PlayerCharacter::GetSingleton();
			
			// Phase 1: Only get health if debug logging is enabled
			float healthBefore = 0.0f;
			if (settings->debugLogging && player) {
				healthBefore = player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
				logger::info("[ARROW-COLLISION] Hook called - Projectile: {:08X}, Hits: {}, PlayerHealth: {:.1f}", 
					a_this ? a_this->GetFormID() : 0,
					a_collector ? a_collector->hits.size() : 0,
					healthBefore);
			}
			
			// Check if projectile was blocked - if so, skip original handler
			if (ShouldIgnoreHit(a_this, a_collector)) {
				if (settings->debugLogging && player) {
					float healthAfterBlock = player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
					logger::info("[ARROW-COLLISION] Block successful - ignoring hit. Health after: {:.1f} (diff: {:.1f})", 
						healthAfterBlock, healthBefore - healthAfterBlock);
				}
				return;
			}
			
			// Projectile was not blocked - call original handler
			_arrowCollision(a_this, a_collector);
			
			if (settings->debugLogging && player) {
				float healthAfterHit = player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
				logger::info("[ARROW-COLLISION] Passed to original handler. Health after: {:.1f} (diff: {:.1f})", 
					healthAfterHit, healthBefore - healthAfterHit);
			}
		}

		// Missile collision handler - matches Valhalla Combat pattern
		static void OnMissileCollision(RE::Projectile* a_this, RE::hkpAllCdPointCollector* a_collector)
		{
			// Phase 1: Cache singleton pointers at start
			auto* settings = Settings::GetSingleton();
			auto* player = RE::PlayerCharacter::GetSingleton();
			
			// Phase 1: Only get health if debug logging is enabled
			float healthBefore = 0.0f;
			if (settings->debugLogging && player) {
				healthBefore = player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
				logger::info("[MISSILE-COLLISION] Hook called - Projectile: {:08X}, Hits: {}, PlayerHealth: {:.1f}", 
					a_this ? a_this->GetFormID() : 0,
					a_collector ? a_collector->hits.size() : 0,
					healthBefore);
			}
			
			// Check if projectile was blocked - if so, skip original handler
			if (ShouldIgnoreHit(a_this, a_collector)) {
				if (settings->debugLogging && player) {
					float healthAfterBlock = player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
					logger::info("[MISSILE-COLLISION] Block successful - ignoring hit. Health after: {:.1f} (diff: {:.1f})", 
						healthAfterBlock, healthBefore - healthAfterBlock);
				}
				return;
			}
			
			// Projectile was not blocked - call original handler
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

	// Event handler for projectile hit - prevents hit events for blocked projectiles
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

		// Phase 3: Early return for blocked projectiles before any string operations
		if (a_event->projectile != 0) {
			if (BlockedProjectiles::IsBlocked(a_event->projectile)) {
				// Phase 1: Only log if debug logging is enabled
				if (Settings::GetSingleton()->debugLogging) {
					logger::debug("[HIT-EVENT] Blocked projectile {:08X} - preventing hit event (no blood/pain effects)", 
						a_event->projectile);
				}
				return RE::BSEventNotifyControl::kStop;  // Prevent hit event from being processed
			}
		}

		// Phase 3: Early return before any expensive operations if debug is disabled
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

			// Phase 3: Only build strings if debug is enabled (lazy evaluation)
			// Phase 1: Cache singleton pointer
			auto* player = RE::PlayerCharacter::GetSingleton();
			
			if (settings->debugLogging || settings->debugOnScreen) {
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

				bool isBlocking = player && player->IsBlocking();
				float currentHealth = player ? player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth) : 0.0f;

				DebugMessage(fmt::format("[HIT-EVENT] Projectile {:08X} from {} (weapon: {}) - Blocking: {} - Health: {:.1f}", 
					a_event->projectile, aggressorName, weaponName, isBlocking ? "Yes" : "No", currentHealth));
			}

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

	// Clear tracked projectiles when sets get too large (handled in TryProcess/MarkAsBlocked)
	// No need for frame updates - size limits prevent unbounded growth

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
