Scriptname VSUFramework

Int[] Function GetVersion() Global Native

Function ActorChangeClothingState(String modID, Actor vsuActor, Int newState, Bool unequipUnknownItems, Bool unequipUnreplacedItems, Bool removeOldItems) Global Native
Function ActorForceChangeClothingState(String modID, Actor vsuActor, Int newState, Bool unequipUnknownItems, Bool unequipUnreplacedItems, Bool removeOldItems, Bool forceWornItem, Bool equipDelay = False) Global Native
Function ActorChangeSlotClothingState(String modID, Int slotValue, Actor vsuActor, Int newState, Bool unequipUnknownItems, Bool unequipUnreplacedItems, Bool removeOldItems) Global Native
Function ActorForceChangeSlotClothingState(String modID, Int slotValue, Actor vsuActor, Int newState, Bool unequipUnknownItems, Bool unequipUnreplacedItems, Bool removeOldItems, Bool forceWornItem, Bool equipDelay = False) Global Native

Int Function GetActorClothingState(String modID, Actor vsuActor) Global Native
Int Function GetActorSlotClothingState(String modID, Int slotValue, Actor vsuActor) Global Native
Bool Function GetActorSlotHasClothingState(String modID, Int slotValue, Actor vsuActor, Int newState) Global Native

Function RebuildDatabase() Global Native
