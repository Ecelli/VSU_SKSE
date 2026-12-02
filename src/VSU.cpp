#include "VSU.h"

#include "Utils.h"

#include <algorithm>

namespace
{
	// A missing base counts as female, matching the original's "female or -1" branch.
	[[nodiscard]] bool IsFemale(const RE::Actor& a_actor)
	{
		const auto* base = a_actor.GetActorBase();
		return base && base->GetSex() != RE::SEX::kMale;
	}
}

namespace VSU
{
	void Load()
	{
		Rules::Load();
	}

    // Mirrors SKSE implementation
	RE::TESObjectARMO* GetWornForm(RE::Actor* a_actor, std::uint32_t a_slotMask)
	{
		if (!a_actor || a_slotMask == 0) {
			return nullptr;
		}

		auto* changes = a_actor->GetInventoryChanges(true);
		if (!changes || !changes->entryList) {
			return nullptr;
		}

		for (auto* entry : *changes->entryList) {
			if (!entry || !entry->object || !entry->IsWorn()) {
				continue;
			}
			auto* armor = entry->object->As<RE::TESObjectARMO>();
			if (armor && (armor->GetSlotMask().underlying() & a_slotMask) != 0) {
				return armor;
			}
		}
		return nullptr;
	}

	std::int32_t GetActorSlotClothingState(std::string_view a_modID, std::uint32_t a_slotMask, RE::Actor* a_actor)
	{
		const auto* armor = GetWornForm(a_actor, a_slotMask);
		return armor ? Rules::GetItemState(a_modID, armor->GetFormID(), IsFemale(*a_actor)) : 0;
	}

	std::int32_t GetActorClothingState(std::string_view a_modID, RE::Actor* a_actor)
	{
		if (!a_actor) {
			return 0;
		}

		const bool female = IsFemale(*a_actor);
		std::int32_t highest = 0;
		// The original loops 0x1 .. 0x40000000, so bit 31 is never queried.
		for (std::uint32_t slotMask = 0x1; slotMask < 0x80000000u; slotMask <<= 1) {
			if (const auto* armor = GetWornForm(a_actor, slotMask)) {
				highest = std::max(highest, Rules::GetItemState(a_modID, armor->GetFormID(), female));
			}
		}
		return highest;
	}

	bool GetActorSlotHasClothingState(std::string_view a_modID, std::uint32_t a_slotMask, RE::Actor* a_actor, std::int32_t a_newState)
	{
		const auto* armor = GetWornForm(a_actor, a_slotMask); // also checks actor
		if (!armor) {
			return false;
		}
		return Rules::GetTargetItem(a_modID, armor->GetFormID(), a_newState, IsFemale(*a_actor)) != 0;
	}
}
