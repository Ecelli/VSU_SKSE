#include "VSU.h"

#include "Utils.h"

#include <algorithm>
#include <optional>
#include <string>

namespace
{
	// A missing base counts as female, matching the original's "female or -1" branch.
	[[nodiscard]] bool IsFemale(const RE::Actor& a_actor)
	{
		const auto* base = a_actor.GetActorBase();
		return base && base->GetSex() != RE::SEX::kMale;
	}

	// A worn inventory instance: the base form and the exact copy carrying the extra data.
	struct InventoryItem
	{
		RE::TESBoundObject* item{};
		RE::ExtraDataList*  extra{};

		// The armour view of item; null when the form is not armour.
		[[nodiscard]] RE::TESObjectARMO* armor() const { return item ? item->As<RE::TESObjectARMO>() : nullptr; }
	};

	// The original all-slots loop runs 0x1 .. 0x40000000, so bit 31 is never queried.
	template <class F>
	void ForEachSlotMask(F&& a_func)
	{
		for (std::uint32_t slotMask = 0x1; slotMask < 0x80000000u; slotMask <<= 1) {
			a_func(slotMask);
		}
	}

	// The first inventory instance accepted by a_predicate; every lookup shares this walk.
	// The search matches SKSE's Actor.GetWornForm, But generalized via callback function
	template <class F>
	[[nodiscard]] std::optional<InventoryItem> FindInventoryItem(RE::Actor* a_actor, F&& a_predicate)
	{
		if (!a_actor) {
			return std::nullopt;
		}

		auto* changes = a_actor->GetInventoryChanges(true);
		if (!changes || !changes->entryList) {
			return std::nullopt;
		}

		for (auto* entry : *changes->entryList) {
			if (!entry || !entry->object || !entry->extraLists) {
				continue;
			}

			for (auto* extra : *entry->extraLists) {
				if (extra && a_predicate(entry->object, extra)) {
					return InventoryItem{ entry->object, extra };
				}
			}
		}

		return std::nullopt;
	}

	// The exact worn instance in a slot, not just the base form. 
	[[nodiscard]] std::optional<InventoryItem> FindWornItemBySlot(RE::Actor* a_actor, std::uint32_t a_slotMask)
	{
		if (!a_actor || a_slotMask == 0) {
			return std::nullopt;
		}

		return FindInventoryItem(a_actor, [a_slotMask](RE::TESBoundObject* a_item, RE::ExtraDataList* a_extra) {
			const auto* armor = a_item->As<RE::TESObjectARMO>();
			return armor && (armor->GetSlotMask().underlying() & a_slotMask) != 0 && a_extra->GetWorn();
		});
	}

	// The worn extra of a specific base form, or null when that form is not worn.
	[[nodiscard]] RE::ExtraDataList* FindItemWornInstance(RE::Actor* a_actor, RE::TESBoundObject* a_item)
	{
		if (!a_actor || !a_item) {
			return nullptr;
		}

		const auto instance = FindInventoryItem(a_actor, [a_item](RE::TESBoundObject* a_object, RE::ExtraDataList* a_extra) {
			return a_object == a_item && a_extra->GetWorn();
		});
		return instance ? instance->extra : nullptr;
	}

	// The exact instance a_extra, or null when it is no longer in the inventory.
	[[nodiscard]] RE::ExtraDataList* FindItemInInventory(RE::Actor* a_actor, RE::TESBoundObject* a_item, RE::ExtraDataList* a_extra)
	{
		if (!a_actor || !a_item || !a_extra) {
			return nullptr;
		}

		const auto instance = FindInventoryItem(a_actor, [a_item, a_extra](RE::TESBoundObject* a_object, RE::ExtraDataList* a_extraList) {
			return a_object == a_item && a_extraList == a_extra;
		});
		return instance ? instance->extra : nullptr;
	}

	// Mirrors WornObject.GetItemMaxCharge. It reports a charge for weapons only; VSU swaps
	// armour, so the value is 0 there.
	[[nodiscard]] std::uint16_t GetItemMaxCharge(const RE::TESBoundObject* a_base, const RE::ExtraDataList* a_extra)
	{
		const auto* weapon = a_base ? a_base->As<RE::TESObjectWEAP>() : nullptr;
		if (!weapon) {
			return 0;
		}
		if (weapon->formEnchanting) {
			return weapon->amountofEnchantment;
		}
		if (a_extra) {
			if (const auto* enchantment = a_extra->GetByType<RE::ExtraEnchantment>()) {
				return enchantment->charge;
			}
		}
		return 0;
	}

	struct WornProperties
	{
		RE::EnchantmentItem* enchantment{};
		std::uint16_t       enchantmentCharge{};
		float               health{ 1.0F };
		std::string         displayName;
	};

	// Mirrors WornObject.GetEnchantment/GetItemMaxCharge/GetItemHealthPercent/GetDisplayName.
	[[nodiscard]] WornProperties CaptureWornProperties(RE::TESObjectARMO* a_armor, RE::ExtraDataList* a_extra)
	{
		WornProperties properties;
		if (!a_armor || !a_extra) {
			return properties;
		}

		if (const auto* enchantment = a_extra->GetByType<RE::ExtraEnchantment>()) {
			properties.enchantment = enchantment->enchantment;
		}
		properties.enchantmentCharge = GetItemMaxCharge(a_armor, a_extra);
		if (const auto* health = a_extra->GetByType<RE::ExtraHealth>()) {
			properties.health = health->health;
		}
		if (const char* name = a_extra->GetDisplayName(a_armor)) {
			properties.displayName = name;
		}
		return properties;
	}

	// Mirrors WornObject.SetItemHealthPercent: replace the existing temper value or add one.
	void SetItemHealthPercent(RE::ExtraDataList* a_extra, float a_health)
	{
		if (!a_extra) {
			return;
		}
		if (auto* health = a_extra->GetByType<RE::ExtraHealth>()) {
			health->health = a_health;
		} else {
			a_extra->Add(new RE::ExtraHealth(a_health));
		}
	}

	// Mirrors the property transfer the original performs after equipping the new item.
	void ApplyWornProperties(RE::Actor* a_actor, RE::TESBoundObject* a_item, RE::ExtraDataList* a_extra, const WornProperties& a_properties)
	{
		if (!a_actor || !a_item || !a_extra) {
			return;
		}

		const auto formType = a_item->GetFormType();
		if (formType != RE::FormType::Weapon && formType != RE::FormType::Armor) {
			return;
		}

		if (a_properties.enchantment) {
			a_extra->SetEnchantment(a_properties.enchantment, a_properties.enchantmentCharge, false);
			if (formType == RE::FormType::Armor) {
				a_actor->UpdateArmorAbility(a_item, a_extra);
			}
			if (!a_properties.displayName.empty()) {
				a_extra->SetOverrideName(a_properties.displayName.c_str());
			}
		}
		SetItemHealthPercent(a_extra, a_properties.health);
	}

	// The original EquipItem/UnequipItem calls are silent; applyNow keeps the next steps in
	// sync with the new equipment state.
	void EquipItem(RE::Actor* a_actor, RE::TESBoundObject* a_item, bool a_preventRemoval)
	{
		auto* equipManager = RE::ActorEquipManager::GetSingleton();
		if (equipManager) {
			equipManager->EquipObject(a_actor, a_item, nullptr, 1, nullptr, true, a_preventRemoval, false, true);
		}
	}

	// a_item is a worn instance straight from FindWornItemBySlot, so it can be
	// unequipped directly without another inventory walk.
	void UnequipItem(RE::Actor* a_actor, const InventoryItem& a_item)
	{
		auto* armor = a_item.armor();
		if (!a_actor || !armor || !a_item.extra) {
			return;
		}
		auto* equipManager = RE::ActorEquipManager::GetSingleton();
		if (equipManager) {
			equipManager->UnequipObject(a_actor, armor, a_item.extra, 1, nullptr, true, false, false, true, nullptr);
		}
	}

	// Capture-before / equip / transfer-after, then returns the exact old instance to remove, if
	// any. The order matters: properties are read while the old item is still worn and written
	// once the new one is.
	[[nodiscard]] RE::ExtraDataList* SwapItems(RE::Actor* a_actor, const InventoryItem& a_current, RE::TESBoundObject* a_target,
		bool a_preserve, bool a_forceWornItem)
	{
		auto* armor = a_current.armor();
		if (!a_actor || !armor || !a_target) {
			return nullptr;
		}

		WornProperties properties;
		if (a_preserve) {
			properties = CaptureWornProperties(armor, a_current.extra);
			// Add a fresh copy first, as the original does, so an existing inventory copy
			// cannot be mistaken for the item being equipped.
			a_actor->AddObjectToContainer(a_target, nullptr, 1, nullptr);
		}

		EquipItem(a_actor, a_target, a_forceWornItem);

		if (!a_preserve) {
			return nullptr;
		}
		if (auto* newExtra = FindItemWornInstance(a_actor, a_target)) {
			ApplyWornProperties(a_actor, a_target, newExtra, properties);
		}
		// Equipping can drop an old extra list that only held the worn flag, so the instance is
		// looked up again before removal.
		return FindItemInInventory(a_actor, a_current.item, a_current.extra);
	}

	// Applies the state change to one worn item, mirroring VSUFramework.psc. Unknown items are
	// handled first because the original unequips them even when a_newState is also 0.
	void ChangeWornItem(RE::Actor* a_actor, const InventoryItem& a_item, std::string_view a_modID, std::int32_t a_newState,
		bool a_unequipUnknownItems, bool a_unequipUnreplacedItems, bool a_removeOldItems, bool a_forceWornItem)
	{
		const bool female = IsFemale(*a_actor);
		const auto state = Rules::GetItemState(a_modID, a_item.armor()->GetFormID(), female);

		// No rule for this item/sex: there is no target and only unequip-unknown applies.
		if (state == 0) {
			if (a_unequipUnknownItems) {
				UnequipItem(a_actor, a_item);
			}
			return;
		}
		if (state == a_newState) {
			return;
		}

		const auto targetID = Rules::GetTargetItem(a_modID, a_item.armor()->GetFormID(), a_newState, female);
		auto* targetForm = targetID ? RE::TESForm::LookupByID(targetID) : nullptr;
		auto* target = targetForm ? targetForm->As<RE::TESBoundObject>() : nullptr;

		// Known item without a replacement for the requested state. The original's bodyState != 0
		// guard is already guaranteed by the state == 0 return above.
		if (!target) {
			if (a_unequipUnreplacedItems) {
				UnequipItem(a_actor, a_item);
			}
			return;
		}

		auto* oldExtra = SwapItems(a_actor, a_item, target, a_removeOldItems, a_forceWornItem);
		if (a_removeOldItems && oldExtra) {
			a_actor->RemoveItem(a_item.armor(), 1, RE::ITEM_REMOVE_REASON::kRemove, oldExtra, nullptr);
		}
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
		const auto item = FindWornItemBySlot(a_actor, a_slotMask);
		return item ? item->armor() : nullptr;
	}

	std::int32_t GetActorSlotClothingState(std::string_view a_modID, std::uint32_t a_slotMask, RE::Actor* a_actor)
	{
		const auto item = FindWornItemBySlot(a_actor, a_slotMask);
		return item ? Rules::GetItemState(a_modID, item->armor()->GetFormID(), IsFemale(*a_actor)) : 0;
	}

	std::int32_t GetActorClothingState(std::string_view a_modID, RE::Actor* a_actor)
	{
		if (!a_actor) {
			return 0;
		}

		const bool female = IsFemale(*a_actor);
		std::int32_t highest = 0;
		ForEachSlotMask([&](std::uint32_t a_slotMask) {
			if (const auto* armor = GetWornForm(a_actor, a_slotMask)) {
				highest = std::max(highest, Rules::GetItemState(a_modID, armor->GetFormID(), female));
			}
		});
		return highest;
	}

	bool GetActorSlotHasClothingState(std::string_view a_modID, std::uint32_t a_slotMask, RE::Actor* a_actor, std::int32_t a_newState)
	{
		const auto item = FindWornItemBySlot(a_actor, a_slotMask);
		if (!item) {
			return false;
		}
		return Rules::GetTargetItem(a_modID, item->armor()->GetFormID(), a_newState, IsFemale(*a_actor)) != 0;
	}

	void ActorChangeClothingState(std::string_view a_modID, RE::Actor* a_actor, std::int32_t a_newState,
		bool a_unequipUnknownItems, bool a_unequipUnreplacedItems, bool a_removeOldItems)
	{
		ActorForceChangeClothingState(a_modID, a_actor, a_newState, a_unequipUnknownItems, a_unequipUnreplacedItems, a_removeOldItems, false);
	}

	// Same unit as the slot function, for every body slot mask, mirroring VSUFramework.psc.
	void ActorForceChangeClothingState(std::string_view a_modID, RE::Actor* a_actor, std::int32_t a_newState,
		bool a_unequipUnknownItems, bool a_unequipUnreplacedItems, bool a_removeOldItems, bool a_forceWornItem)
	{
		if (!a_actor) {
			return;
		}

		ForEachSlotMask([&](std::uint32_t a_slotMask) {
			ActorForceChangeSlotClothingState(a_modID, a_slotMask, a_actor, a_newState, a_unequipUnknownItems, a_unequipUnreplacedItems, a_removeOldItems, a_forceWornItem);
		});
	}

	void ActorChangeSlotClothingState(std::string_view a_modID, std::uint32_t a_slotMask, RE::Actor* a_actor,
		std::int32_t a_newState, bool a_unequipUnknownItems, bool a_unequipUnreplacedItems, bool a_removeOldItems)
	{
		ActorForceChangeSlotClothingState(a_modID, a_slotMask, a_actor, a_newState, a_unequipUnknownItems, a_unequipUnreplacedItems, a_removeOldItems, false);
	}

	void ActorForceChangeSlotClothingState(std::string_view a_modID, std::uint32_t a_slotMask, RE::Actor* a_actor,
		std::int32_t a_newState, bool a_unequipUnknownItems, bool a_unequipUnreplacedItems, bool a_removeOldItems,
		bool a_forceWornItem)
	{
		if (!a_actor) {
			return;
		}
		if (const auto item = FindWornItemBySlot(a_actor, a_slotMask)) {
			ChangeWornItem(a_actor, *item, a_modID, a_newState, a_unequipUnknownItems, a_unequipUnreplacedItems, a_removeOldItems, a_forceWornItem);
		}
	}
}
