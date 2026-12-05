/*  
 Copyright (C) 2026  Ecelli

 This program is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/
 
#include "VSU.h"

#include "Utils.h"

#include <algorithm>
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <thread>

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

	// The original waits Utility.Wait(0.2) after equipping before writing properties. The wait
	// lives on a background thread (a plain sleep, like the usual heartbeat pattern) because
	// SKSE drains re-queued tasks in the same pass, so a task-queue timer cannot span frames.
	constexpr std::chrono::milliseconds kSwapSettleDelay{ 200 };

	// Everything the delayed transfer needs, held by value across threads.
	struct PendingSwap
	{
		RE::FormID         actor{};
		RE::FormID         target{};
		RE::FormID         oldItem{};
		RE::ExtraDataList* oldExtra{};
		WornProperties     properties;
	};

	// Applies the captured properties to the worn instance and removes the old instance.
	// Always runs on the main thread (posted via the SKSE task interface).
	void RunSwapContinuation(std::shared_ptr<PendingSwap> a_pending)
	{
		auto* actor = RE::TESForm::LookupByID<RE::Actor>(a_pending->actor);
		auto* target = RE::TESForm::LookupByID<RE::TESBoundObject>(a_pending->target);
		if (!actor || !target) {
			logger::warn("Swap continuation: actor {:#x} or target {:#x} no longer exists, transfer skipped",
				a_pending->actor, a_pending->target);
			return;
		}

		// Kept at info level: users debugging a failed transfer can tell an equip that never
		// landed (target-in-inventory=no) from a lookup problem (item-query=NOTFOUND).
		const auto wornByItem = FindItemWornInstance(actor, target);
		const auto anyInstance = FindInventoryItem(actor, [target](RE::TESBoundObject* a_object, RE::ExtraDataList*) {
			return a_object == target;
		});
		logger::info("Swap continuation: item-query={} target-in-inventory={}",
			wornByItem ? "FOUND" : "NOTFOUND", anyInstance ? "yes" : "no");

		if (wornByItem) {
			ApplyWornProperties(actor, target, wornByItem, a_pending->properties);
			logger::debug("Swap continuation: applied properties to worn instance of {:#x}", target->GetFormID());
		} else {
			logger::warn("Swap continuation: worn instance of {:#x} not found after delay", target->GetFormID());
		}

		auto* oldItem = RE::TESForm::LookupByID<RE::TESBoundObject>(a_pending->oldItem);
		if (oldItem && a_pending->oldExtra) {
			// Equipping can drop an old extra list that only held the worn flag, so the
			// instance is looked up again before removal.
			if (auto* oldExtra = FindItemInInventory(actor, oldItem, a_pending->oldExtra)) {
				actor->RemoveItem(oldItem, 1, RE::ITEM_REMOVE_REASON::kRemove, oldExtra, nullptr);
				logger::debug("Swap continuation: removed old instance {:#x}", oldItem->GetFormID());
			} else {
				logger::warn("Swap continuation: old instance {:#x} no longer in inventory", oldItem->GetFormID());
			}
		}
	}

	// The original EquipItem/UnequipItem calls are silent; applyNow keeps the next steps in
	// sync with the new equipment state.
	void EquipItem(RE::Actor* a_actor, RE::TESBoundObject* a_item, bool a_preventRemoval)
	{
		auto* equipManager = RE::ActorEquipManager::GetSingleton();
		if (equipManager) {
            //                       (a_actor, object, Extra, count, slot , queue, a_forceEquip ,  playSounds, Now);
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

	// Capture-before / equip / hand the transfer to a delayed continuation, mirroring
	// VSUFramework.psc, which waits Utility.Wait(0.2) before writing the properties and
	// removing the old item.
	void SwapItems(RE::Actor* a_actor, const InventoryItem& a_current, RE::TESBoundObject* a_target,
		bool a_preserve, bool a_forceWornItem)
	{
		auto* armor = a_current.armor();
		if (!a_actor || !armor || !a_target) {
			return;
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
			return;
		}

		auto pending = std::make_shared<PendingSwap>();
		pending->actor = a_actor->GetFormID();
		pending->target = a_target->GetFormID();
		pending->oldItem = a_current.item->GetFormID();
		pending->oldExtra = a_current.extra;
		pending->properties = std::move(properties);

		// The sleep runs off the main thread; the actual transfer is posted back to it.
		std::thread([pending]() {
			std::this_thread::sleep_for(kSwapSettleDelay);
			if (auto* tasks = SKSE::GetTaskInterface()) {
				tasks->AddTask([pending] { RunSwapContinuation(pending); });
			} else {
				logger::warn("SwapItems: no SKSE task interface, transfer dropped");
			}
		}).detach();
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

		SwapItems(a_actor, a_item, target, a_removeOldItems, a_forceWornItem);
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
