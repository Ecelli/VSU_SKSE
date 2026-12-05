#pragma once

#include <cstdint>
#include <string_view>

namespace VSU
{
	// Loads the rule database.
	void Load();

	// Returns the worn armour whose slot mask overlaps a_slotMask, mirroring SKSE's
	// Actor.GetWornForm. Null when nothing matches.
	RE::TESObjectARMO* GetWornForm(RE::Actor* a_actor, std::uint32_t a_slotMask);

	// Returns the clothing state of the worn item in a_slotMask, or 0 when unknown.
	std::int32_t GetActorSlotClothingState(std::string_view a_modID, std::uint32_t a_slotMask, RE::Actor* a_actor);

	// Returns the highest clothing state among the worn items, or 0 when none are known.
	std::int32_t GetActorClothingState(std::string_view a_modID, RE::Actor* a_actor);

	// Returns whether the worn item in a_slotMask has a target for a_newState.
	bool GetActorSlotHasClothingState(std::string_view a_modID, std::uint32_t a_slotMask, RE::Actor* a_actor, std::int32_t a_newState);

	// Applies a clothing-state change to every worn item.
	void ActorChangeClothingState(std::string_view a_modID, RE::Actor* a_actor, std::int32_t a_newState,
		bool a_unequipUnknownItems, bool a_unequipUnreplacedItems, bool a_removeOldItems);

	// Applies a clothing-state change to every worn item, using a_forceWornItem as
	// EquipItem's prevent-removal flag.
	void ActorForceChangeClothingState(std::string_view a_modID, RE::Actor* a_actor, std::int32_t a_newState,
		bool a_unequipUnknownItems, bool a_unequipUnreplacedItems, bool a_removeOldItems, bool a_forceWornItem);

	// Applies a clothing-state change to the worn item in a_slotMask.
	void ActorChangeSlotClothingState(std::string_view a_modID, std::uint32_t a_slotMask, RE::Actor* a_actor,
		std::int32_t a_newState, bool a_unequipUnknownItems, bool a_unequipUnreplacedItems, bool a_removeOldItems);

	// Applies a clothing-state change to the worn item in a_slotMask, using a_forceWornItem
	// as EquipItem's prevent-removal flag.
	void ActorForceChangeSlotClothingState(std::string_view a_modID, std::uint32_t a_slotMask, RE::Actor* a_actor,
		std::int32_t a_newState, bool a_unequipUnknownItems, bool a_unequipUnreplacedItems, bool a_removeOldItems,
		bool a_forceWornItem);
}
