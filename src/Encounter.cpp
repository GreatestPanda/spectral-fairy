#include "Encounter.h"

#include "Config.h"

#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <string>
#include <thread>

using namespace std::literals;

namespace sf::encounter
{
	namespace
	{
		constexpr auto kPluginFile = "SpectralFairy.esp"sv;
		constexpr RE::FormID kNpcLocalID = 0x802;     // NPC_ SpectralFairySlowBlink
		constexpr RE::FormID kPlacedLocalID = 0x803;  // GLOB SpectralFairySlowBlinkPlaced
		constexpr float kUnitsPerFoot = 21.33f;       // 70 units per meter

		RE::SpellItem* g_spell{ nullptr };
		RE::TESNPC* g_npc{ nullptr };
		RE::TESGlobal* g_placed{ nullptr };
		std::string g_lastInteriorEDID;

		constexpr const char* kIntro =
			"SlowBlink looks up from the fire, tail flicking.\n\n"
			"\"Ah. Another one crawls out of the mountain alive. Sit, sit - the rabbit is nearly done, "
			"and SlowBlink has been talking only to the wind for days.\n\n"
			"This one studies the wild fae of these hills. Tricky spirits, quick as a thought, they dart "
			"and dive and burst like embers when they strike. SlowBlink has learned to bind one with a "
			"far-speaker's rod and see through its eyes.\n\n"
			"The College at Winterhold will not hear a Khajiit who only talks. So SlowBlink makes spells, "
			"and spells must be tested. You look like someone who will meet many enemies. Take this, "
			"walker. Pull the throttle low to wake the fairy. Fly it true. And tell the mages of "
			"Winterhold whose spell it was.\"";

		std::string Lower(std::string s)
		{
			std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return s;
		}

		// "Skyrim.esm|0x0001B1D1" -> form, or nullptr
		RE::TESForm* ParseForm(const std::string& a_spec)
		{
			const auto bar = a_spec.find('|');
			if (bar == std::string::npos)
				return nullptr;
			try {
				const auto id = static_cast<RE::FormID>(std::stoul(a_spec.substr(bar + 1), nullptr, 16)) & 0x00FFFFFF;
				return RE::TESDataHandler::GetSingleton()->LookupForm(id, a_spec.substr(0, bar));
			} catch (...) {
				return nullptr;
			}
		}

		// Finds the first form of type T whose .nif path contains every keyword.
		template <class T>
		RE::TESBoundObject* FindByModel(std::initializer_list<const char*> a_keywords)
		{
			for (auto form : RE::TESDataHandler::GetSingleton()->GetFormArray<T>()) {
				if (!form)
					continue;
				const char* model = form->GetModel();
				if (!model || !*model)
					continue;
				const auto path = Lower(model);
				bool all = true;
				for (auto kw : a_keywords)
					all = all && path.find(kw) != std::string::npos;
				if (all) {
					SKSE::log::info("Using {:08X} ({}) for '{}'", form->GetFormID(), model, *a_keywords.begin());
					return form;
				}
			}
			return nullptr;
		}

		RE::TESBoundObject* ResolveProp(const std::string& a_override, RE::TESBoundObject* (*a_finder)())
		{
			if (!a_override.empty()) {
				if (auto f = ParseForm(a_override); f && f->IsBoundObject())
					return static_cast<RE::TESBoundObject*>(f);
				SKSE::log::warn("Override '{}' not found, searching instead", a_override);
			}
			return a_finder();
		}

		RE::TESObjectARMO* FindArmorByName(const std::string& a_name)
		{
			if (a_name.empty())
				return nullptr;
			for (auto armo : RE::TESDataHandler::GetSingleton()->GetFormArray<RE::TESObjectARMO>()) {
				if (armo && a_name == armo->GetName())
					return armo;
			}
			return nullptr;
		}

		float GroundZ(const RE::NiPoint3& a_at, float a_fallback)
		{
			auto player = RE::PlayerCharacter::GetSingleton();
			auto cell = player ? player->GetParentCell() : nullptr;
			auto world = cell ? cell->GetbhkWorld() : nullptr;
			if (!world)
				return a_fallback;
			const float s = RE::bhkWorld::GetWorldScale();
			RE::bhkPickData pick{};
			pick.rayInput.from = RE::hkVector4(a_at.x * s, a_at.y * s, (a_at.z + 1500.0f) * s, 0.0f);
			pick.rayInput.to = RE::hkVector4(a_at.x * s, a_at.y * s, (a_at.z - 3000.0f) * s, 0.0f);
			pick.rayInput.filterInfo = static_cast<std::uint32_t>(RE::COL_LAYER::kLOS);
			world->PickObject(pick);
			if (!pick.rayOutput.HasHit())
				return a_fallback;
			return (a_at.z + 1500.0f) - 4500.0f * pick.rayOutput.hitFraction;
		}

		RE::NiPointer<RE::TESObjectREFR> Place(RE::TESBoundObject* a_base, const RE::NiPoint3& a_pos, float a_heading)
		{
			auto player = RE::PlayerCharacter::GetSingleton();
			if (!a_base || !player)
				return nullptr;
			auto ref = player->PlaceObjectAtMe(a_base, true);
			if (!ref)
				return nullptr;
			ref->data.angle = { 0.0f, 0.0f, a_heading };
			ref->SetPosition(a_pos);
			return ref;
		}

		void SetUpCamp()
		{
			const auto& cfg = GetConfig();
			auto player = RE::PlayerCharacter::GetSingleton();
			if (!player || !g_npc || !g_placed || g_placed->value != 0.0f)
				return;
			auto cell = player->GetParentCell();
			if (!cell || !cell->IsExteriorCell())
				return;

			// The player has just stepped out of the cave and is facing away from it.
			const float heading = player->GetAngleZ();
			const RE::NiPoint3 fwd{ std::sin(heading), std::cos(heading), 0.0f };
			const RE::NiPoint3 right{ fwd.y, -fwd.x, 0.0f };
			const auto origin = player->GetPosition();

			RE::NiPoint3 fire = origin + fwd * static_cast<float>(cfg.slowBlinkDistanceFeet * kUnitsPerFoot) +
			                    right * static_cast<float>(cfg.slowBlinkSideFeet * kUnitsPerFoot);
			fire.z = GroundZ(fire, origin.z);

			auto campfire = ResolveProp(cfg.campfireForm, []() {
				auto f = FindByModel<RE::TESObjectSTAT>({ "campfire", "burning" });
				return f ? f : FindByModel<RE::BGSMovableStatic>({ "campfire" });
			});
			auto spit = ResolveProp(cfg.cookingSpitForm, []() { return FindByModel<RE::TESFurniture>({ "cookingspit" }); });

			Place(campfire, fire, 0.0f);
			auto spitRef = Place(spit, fire, heading);

			// SlowBlink sits on the far side of the fire, facing the cave so he sees who comes out.
			RE::NiPoint3 seat = fire + fwd * 90.0f;
			seat.z = GroundZ(seat, fire.z);
			const float faceCave = heading + 3.14159265f;
			auto npcRef = Place(g_npc, seat, faceCave);
			if (!npcRef) {
				SKSE::log::error("Could not place SlowBlink");
				return;
			}
			g_placed->value = 1.0f;
			SKSE::log::info("SlowBlink's camp set at ({:.0f}, {:.0f}, {:.0f})", fire.x, fire.y, fire.z);

			auto actor = npcRef->As<RE::Actor>();
			if (actor) {
				if (auto robe = FindArmorByName(cfg.slowBlinkRobe)) {
					actor->AddObjectToContainer(robe, nullptr, 1, nullptr);
					RE::ActorEquipManager::GetSingleton()->EquipObject(actor, robe);
				}
			}

			// Give the AI a moment to come up, then send him to cook at the spit.
			if (spitRef && actor) {
				const auto spitHandle = spitRef->GetHandle();
				const auto npcHandle = npcRef->GetHandle();
				std::thread([spitHandle, npcHandle]() {
					std::this_thread::sleep_for(3s);
					SKSE::GetTaskInterface()->AddTask([spitHandle, npcHandle]() {
						auto s = spitHandle.get();
						auto n = npcHandle.get();
						if (s && n)
							s->ActivateRef(n.get(), 0, nullptr, 1, false);
					});
				}).detach();
			}
		}

		class CellSink : public RE::BSTEventSink<RE::BGSActorCellEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::BGSActorCellEvent* a_event,
				RE::BSTEventSource<RE::BGSActorCellEvent>*) override
			{
				if (!a_event || a_event->flags != RE::BGSActorCellEvent::CellFlag::kEnter)
					return RE::BSEventNotifyControl::kContinue;
				auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(a_event->cellID);
				if (!cell)
					return RE::BSEventNotifyControl::kContinue;

				if (!cell->IsExteriorCell()) {
					const char* edid = cell->GetFormEditorID();
					g_lastInteriorEDID = edid ? edid : "";
				} else if (!g_lastInteriorEDID.empty() &&
						   Lower(g_lastInteriorEDID) == Lower(GetConfig().slowBlinkCaveCell) && g_placed &&
						   g_placed->value == 0.0f && GetConfig().slowBlinkEnabled) {
					g_lastInteriorEDID.clear();
					// Wait until the player is standing outside, then build the camp.
					std::thread([]() {
						std::this_thread::sleep_for(1500ms);
						SKSE::GetTaskInterface()->AddTask([]() { SetUpCamp(); });
					}).detach();
				} else {
					g_lastInteriorEDID.clear();
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		class ActivateSink : public RE::BSTEventSink<RE::TESActivateEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::TESActivateEvent* a_event,
				RE::BSTEventSource<RE::TESActivateEvent>*) override
			{
				auto player = RE::PlayerCharacter::GetSingleton();
				if (!a_event || !a_event->objectActivated || a_event->actionRef.get() != player || !g_spell)
					return RE::BSEventNotifyControl::kContinue;
				if (a_event->objectActivated->GetBaseObject() != g_npc || player->HasSpell(g_spell))
					return RE::BSEventNotifyControl::kContinue;

				SKSE::GetTaskInterface()->AddTask([]() {
					auto p = RE::PlayerCharacter::GetSingleton();
					if (!p || p->HasSpell(g_spell))
						return;
					RE::DebugMessageBox(kIntro);
					p->AddSpell(g_spell);
					RE::DebugNotification("Spell learned: Spectral Fairy");
				});
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	void Init(RE::SpellItem* a_spell)
	{
		g_spell = a_spell;
		auto dh = RE::TESDataHandler::GetSingleton();
		g_npc = dh->LookupForm<RE::TESNPC>(kNpcLocalID, kPluginFile);
		g_placed = dh->LookupForm<RE::TESGlobal>(kPlacedLocalID, kPluginFile);
		if (!g_npc || !g_placed) {
			SKSE::log::error("SlowBlink records missing from {}", kPluginFile);
			return;
		}

		static CellSink cellSink;
		static ActivateSink activateSink;
		if (auto player = RE::PlayerCharacter::GetSingleton())
			player->AsBGSActorCellEventSource()->AddEventSink(&cellSink);
		RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESActivateEvent>(&activateSink);
		SKSE::log::info("SlowBlink waits outside {}", GetConfig().slowBlinkCaveCell);
	}
}
