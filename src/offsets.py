# Offset e RVA per PUKEY GODDESS SHOT TRICK build 1.0.1.3088 (UE 5.8)
# Generato da docs/tools/gen_data.py - verificare dopo ogni aggiornamento del gioco.

class GameOffsets:
    # --- modulo ---
    GUObjectArrayRva = 0x891DB00
    ChunkSize = 64 * 1024
    ItemSize = 0x18
    ItemObject = 0x8

    # --- UObject ---
    UObjectClass = 0x10
    UObjectName = 0x18
    UObjectOuter = 0x20
    UObjectIndex = 0xC

    # vtable BCS_Drinker_Bartender
    BCS_Drinker_BartenderVtableRva = 0x78C1CC8

    # vtable BCS_Drinker_Player
    BCS_Drinker_PlayerVtableRva = 0x78C29C0

    # vtable BCS_DrinkerStatusComponent
    BCS_DrinkerStatusComponentVtableRva = 0x78C1638

    BCS_PlayerProgressSubsystemVtableRva = 0x790C350
    BCS_SaveGameVtableRva = 0x790C0B0
    BCS_MainGameSubsystemVtableRva = 0x790C608
    BCS_SoulSubsystemVtableRva = 0x7922190
    BCS_GlassVtableRva = 0x7907F90

    # --- DrinkerStatusComponent ---
    StatusBusted = 0x120
    StatusCurrent = 0x124
    StatusPrevious = 0x128
    StatusMax = 0x12C
    StatusPercent = 0x130
    StatusLevel = 0x188
    StatusTotalTP = 0x198
    StatusState = 0x1A0

    # --- Drinker ---
    DrinkerStatus = 0x340

    # --- PlayerProgressSubsystem ---
    ProgressCoins = 0x238
    ProgressAlcoholMax = 0x23C
    ProgressAlcoholMaxBonus = 0x240
    ProgressLP = 0x244
    ProgressMaxLP = 0x248
    ProgressPlayerLevel = 0x24C
    ProgressTotalXP = 0x250
    ProgressSoulCapacity = 0x264
    ProgressSoulVariety = 0x268
    ProgressRound = 0x26C
    ProgressClearedRound = 0x270
    ProgressSaveData = 0x3D8

    # --- SaveGame ---
    SaveAlcoholMax = 0x1BC
    SaveCoins = 0x1C4
    SaveLP = 0x1C8
    SavePlayerLevel = 0x1D0
    SaveTotalXP = 0x1D4

    # --- MainGameSubsystem ---
    GamePlayer = 0xB0
    GameBartender = 0xB8
    GameTurn = 0x37C
    GameCoinGainedMultiplier = 0x398
    GameCoinUsedMultiplier = 0x39C
    GameFamCoinGainedMultiplier = 0x3A0
    GameFamRuleGauge = 0x630

    # --- Glass / DrinkDataAsset ---
    GlassDrinkData = 0x2E0
    GlassOpenedToPlayer = 0x2ED
    GlassKnownToPlayer = 0x2EE
    GlassKnownToBartender = 0x2EF
    DrinkAlcohol = 0x4C
    DrinkFinalAlcohol = 0x50
    DrinkTP = 0x5C

    # --- alias di compatibilita' ---
    ObjectOuter = UObjectOuter
    BCS_Drinker_PlayerVtable = BCS_Drinker_PlayerVtableRva