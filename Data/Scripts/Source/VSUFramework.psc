Scriptname VSUFramework

; Returns the plugin version as [major, minor, patch]. New in this port.
Int[] Function GetVersion() Global Native

; Changes the actor's clothing to newState across every body slot mask.
; - modID: namespace of the rules to apply. Only rules with this exact modID are used.
; - vsuActor: the actor whose clothing changes.
; - newState: target state (1-3). Items already in that state are left untouched.
; - unequipUnknownItems: unequip worn items that have no known state (state 0).
; - unequipUnreplacedItems: unequip worn items that have no replacement for newState.
; - removeOldItems: remove replaced items from the inventory. Their enchantment, temper
;   and display name are carried over to the new item.
; Unknown items count as state 0. Nothing happens for a slot already in newState.
Function ActorChangeClothingState(String modID, Actor vsuActor, Int newState, Bool unequipUnknownItems, Bool unequipUnreplacedItems, Bool removeOldItems) Global Native

; Same as ActorChangeClothingState, with two extra options.
; - forceWornItem: equip with abPreventRemoval so the actor (an NPC, typically) will not
;   unequip the item.
; - equipDelay: accepted for compatibility with the original API; not used by this port.
Function ActorForceChangeClothingState(String modID, Actor vsuActor, Int newState, Bool unequipUnknownItems, Bool unequipUnreplacedItems, Bool removeOldItems, Bool forceWornItem, Bool equipDelay = False) Global Native

; Changes the clothing state of a single body slot.
; - slotValue: slot mask to act on, not a plain slot number. These are bit masks such as
;   0x01, 0x02, 0x04, ...; see the Creation Kit's "Slot Masks - Armor" page for the list.
; The remaining parameters behave as in ActorChangeClothingState.
Function ActorChangeSlotClothingState(String modID, Int slotValue, Actor vsuActor, Int newState, Bool unequipUnknownItems, Bool unequipUnreplacedItems, Bool removeOldItems) Global Native

; Same as ActorChangeSlotClothingState, with two extra options.
; - forceWornItem and equipDelay: see ActorForceChangeClothingState.
Function ActorForceChangeSlotClothingState(String modID, Int slotValue, Actor vsuActor, Int newState, Bool unequipUnknownItems, Bool unequipUnreplacedItems, Bool removeOldItems, Bool forceWornItem, Bool equipDelay = False) Global Native

; Returns the actor's current state for modID: the highest state among the worn items.
; Returns 0 when nothing worn is recognized in the rules.
Int Function GetActorClothingState(String modID, Actor vsuActor) Global Native

; Returns the state of the item worn in slotValue (a slot mask).
; Returns 0 when the slot is empty or the item is not recognized.
Int Function GetActorSlotClothingState(String modID, Int slotValue, Actor vsuActor) Global Native

; Returns whether the item worn in slotValue has a replacement defined for newState.
; This asks whether the item can change to newState, not whether it is already in it.
; Returns false when no item is worn in that slot.
Bool Function GetActorSlotHasClothingState(String modID, Int slotValue, Actor vsuActor, Int newState) Global Native

; Re-reads the rule files from Data/vsu.
; Only needed when rule files change during a session; the database is built automatically
; when the game loads data. For compatibility, not recommended its use
Function RebuildDatabase() Global Native
