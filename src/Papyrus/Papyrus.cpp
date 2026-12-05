#include "Papyrus.h"

#include "Utils.h"
#include "VSU.h"

namespace Papyrus {

	static std::vector<int> GetVersion(STATIC_ARGS) {
		return { Plugin::VERSION[0], Plugin::VERSION[1], Plugin::VERSION[2] };
	}

	static void ActorChangeClothingState(
		STATIC_ARGS,
		RE::BSFixedString a_modID,
		RE::Actor* a_actor,
		std::int32_t a_newState,
		bool a_unequipUnknownItems,
		bool a_unequipUnreplacedItems,
		bool a_removeOldItems)
	{
		VSU::ActorChangeClothingState(a_modID, a_actor, a_newState, a_unequipUnknownItems, a_unequipUnreplacedItems, a_removeOldItems);
	}

	static void ActorForceChangeClothingState(
		STATIC_ARGS,
		RE::BSFixedString a_modID,
		RE::Actor* a_actor,
		std::int32_t a_newState,
		bool a_unequipUnknownItems,
		bool a_unequipUnreplacedItems,
		bool a_removeOldItems,
		bool a_forceWornItem,
		[[maybe_unused]] bool a_equipDelay)
	{
		VSU::ActorForceChangeClothingState(a_modID, a_actor, a_newState, a_unequipUnknownItems, a_unequipUnreplacedItems, a_removeOldItems, a_forceWornItem);
	}

	static void ActorChangeSlotClothingState(
		STATIC_ARGS,
		RE::BSFixedString a_modID,
		std::int32_t a_slotValue,
		RE::Actor* a_actor,
		std::int32_t a_newState,
		bool a_unequipUnknownItems,
		bool a_unequipUnreplacedItems,
		bool a_removeOldItems)
	{
		VSU::ActorChangeSlotClothingState(a_modID, static_cast<std::uint32_t>(a_slotValue), a_actor, a_newState, a_unequipUnknownItems, a_unequipUnreplacedItems, a_removeOldItems);
	}

	static void ActorForceChangeSlotClothingState(
		STATIC_ARGS,
		RE::BSFixedString a_modID,
		std::int32_t a_slotValue,
		RE::Actor* a_actor,
		std::int32_t a_newState,
		bool a_unequipUnknownItems,
		bool a_unequipUnreplacedItems,
		bool a_removeOldItems,
		bool a_forceWornItem,
		[[maybe_unused]] bool a_equipDelay)
	{
		VSU::ActorForceChangeSlotClothingState(a_modID, static_cast<std::uint32_t>(a_slotValue), a_actor, a_newState, a_unequipUnknownItems, a_unequipUnreplacedItems, a_removeOldItems, a_forceWornItem);
	}

	static std::int32_t GetActorClothingState(
		STATIC_ARGS,
		RE::BSFixedString a_modID,
		RE::Actor* a_actor)
	{
		return VSU::GetActorClothingState(a_modID, a_actor);
	}

	static std::int32_t GetActorSlotClothingState(
		STATIC_ARGS,
		RE::BSFixedString a_modID,
		std::int32_t a_slotValue,
		RE::Actor* a_actor)
	{
		return VSU::GetActorSlotClothingState(a_modID, static_cast<std::uint32_t>(a_slotValue), a_actor);
	}

	static bool GetActorSlotHasClothingState(
		STATIC_ARGS,
		RE::BSFixedString a_modID,
		std::int32_t a_slotValue,
		RE::Actor* a_actor,
		std::int32_t a_newState)
	{
		return VSU::GetActorSlotHasClothingState(a_modID, static_cast<std::uint32_t>(a_slotValue), a_actor, a_newState);
	}

	static void RebuildDatabase(STATIC_ARGS)
	{
		Rules::Load();
	}

	static bool Bind(VM& a_vm) {
		logger::info("Binding new Papyrus functions..."sv);
		BIND(GetVersion);
		BIND(ActorChangeClothingState);
		BIND(ActorForceChangeClothingState);
		BIND(ActorChangeSlotClothingState);
		BIND(ActorForceChangeSlotClothingState);
		BIND(GetActorClothingState);
		BIND(GetActorSlotClothingState);
		BIND(GetActorSlotHasClothingState);
		BIND(RebuildDatabase);
		logger::info("  - Bound VSUFramework functions to {}"sv, script);

		logger::info("  - Done!"sv);
		SECTION_SEPARATOR;
		return true;
	}

	static bool RegisterImpl(VM* a_vm) {
		return Bind(*a_vm);
	}

	bool RegisterFunctions() {
		auto* papyrusInterface = SKSE::GetPapyrusInterface();
		if (!papyrusInterface) {
			return false;
		}
		return papyrusInterface->Register(RegisterImpl);
	}
}