/**
 * GameManager Structure for The Sims 1 (Makin' Magic / Complete Collection)
 *
 * Global pointer at: 0x00E06C24 (g_pGameManager)
 *
 * Based on reverse engineering of InitializeGameSystems, Lot_GetSimCount,
 * GetPersonId, Sim_CalculateOverallMood, and related functions.
 *
 * IMPORTANT: Persons on the current lot are accessed via:
 *   GameManager->pHouseManager->pCurrentFamily->personsStart/personsEnd
 * NOT via GameManager->pPersonManager (which is a global registry with hash lookup)
 */

#ifndef GAMEMANAGER_H
#define GAMEMANAGER_H

#include <stdint.h>

// Forward declarations
typedef struct HouseManager HouseManager;
typedef struct WorldView WorldView;
typedef struct BehaviorManager BehaviorManager;
typedef struct SoundManager SoundManager;
typedef struct GlobalPalette GlobalPalette;
typedef struct ToolManager ToolManager;
typedef struct NeighborhoodManager NeighborhoodManager;
typedef struct ObjectManager ObjectManager;
typedef struct PersonManager PersonManager;
typedef struct Family Family;
typedef struct FamilyMember FamilyMember;
typedef struct Sim Sim;
typedef struct IdentityData IdentityData;

/**
 * Expansion Pack Flags (offset 0x6A)
 * 
 * Each bit indicates whether an expansion pack is installed/active.
 */
typedef enum ExpansionPackFlags {
    EP_LIVIN_LARGE  = 0x0001,  // "ll" - Expansion Pack 1
    EP_HOUSE_PARTY  = 0x0002,  // "hp" - Expansion Pack 2
    EP_HOT_DATE     = 0x0004,  // "hd" - Expansion Pack 3
    EP_VACATION     = 0x0008,  // "vc" - Expansion Pack 4
    EP_DELUXE       = 0x0010,  // "de" - Deluxe Edition (includes Livin' Large)
    EP_UNLEASHED    = 0x0020,  // "ul" - Expansion Pack 5
    EP_SUPERSTAR    = 0x0040,  // "ss" - Expansion Pack 6
    EP_MAKIN_MAGIC  = 0x0080,  // "sp" - Expansion Pack 7
} ExpansionPackFlags;

/**
 * Main GameManager Structure
 * 
 * Size: at least 0x70 bytes (112 bytes)
 * 
 * This structure serves as the central manager for all game subsystems.
 * It is allocated during InitializeGameSystems and holds pointers to
 * all major game components.
 */
typedef struct GameManager {
    /* 0x00 */ HouseManager*        pHouseManager;       // Created by CreateHouseManager
    /* 0x04 */ WorldView*           pWorldView;          // Created by CreateWorldView (HouseViewer)
    /* 0x08 */ void*                pUnknown_08;         // Unknown purpose
    /* 0x0C */ BehaviorManager*     pBehaviorManager;    // Created by CreateBehaviorManager
    /* 0x10 */ SoundManager*        pSoundManager;       // Created by CreateSoundManager
    /* 0x14 */ GlobalPalette*       pGlobalPalette;      // Created by CreateGlobalPalette (CLUT)
    /* 0x18 */ ToolManager*         pToolManager;        // Created by CreateToolManager
    /* 0x1C */ void*                pCurrentLotInfo;     // Copied from HouseManager+0x20 (LotID, ZoneType, etc.)
    /* 0x20 */ void*                pUnknown_20;         // From FUN_00577890
    /* 0x24 */ NeighborhoodManager* pNeighborhoodManager;// Created by CreateNeighborhoodManager
    /* 0x28 */ PersonManager*       pPersonManager;      // Person manager (contains array of all Sims)
    /* 0x2C */ void*                pVitaboyManager;     // Used with FUN_0051e790
    /* 0x30 */ void*                pSkinManager;        // Used with FUN_005cfdd0
    /* 0x34 */ void*                pUnknown_34;
    /* 0x38 */ void*                pUnknown_38;
    /* 0x3C */ void*                pAnimationManager;   // Used with FUN_00609dc0
    /* 0x40 */ void*                pUnknown_40;
    /* 0x44 */ void*                pUnknown_44;
    /* 0x48 */ void*                pUnknown_48;
    /* 0x4C */ void*                pConfigManager;      // Has vtable access (offset +0x34)
    /* 0x50 */ void*                pUnknown_50;
    /* 0x54 */ void*                pUnknown_54;
    /* 0x58 */ uint32_t             dwUnknown_58;
    /* 0x5C */ uint8_t              bUnknown_5C;
    /* 0x5D */ uint8_t              bAllSpritesLoaded;   // Set to 1 when "all_sprites" config is true
    /* 0x5E */ uint8_t              bUnknown_5E;
    /* 0x5F */ uint8_t              bUnknown_5F;
    /* 0x60 */ uint32_t             dwUnknown_60;
    /* 0x64 */ uint32_t             dwUnknown_64;
    /* 0x68 */ uint16_t             wUnknown_68;
    /* 0x6A */ uint16_t             wExpansionPackFlags; // Bitmask of installed expansion packs
    /* 0x6C */ uint8_t              bUseSplitFars;       // Set to 1 when "Use_Split_Fars" config is true
    /* 0x6D */ uint8_t              bUnknown_6D;
    /* 0x6E */ uint8_t              bUnknown_6E;
    /* 0x6F */ uint8_t              bUnknown_6F;
} GameManager;

/**
 * HouseManager Structure
 *
 * Manages the current lot/house. Contains pointers to the current family,
 * lot data, and expansion pack flags.
 *
 * Key offsets verified from Lot_GetSimCount and InitializeGameSystems.
 */
typedef struct HouseManager {
    /* 0x00 */ void*    pVtable;             // Virtual function table
    /* 0x04 */ uint8_t  _padding_04[0x10];   // Gap: 0x14 - 0x04 = 0x10
    /* 0x14 */ Family*  pCurrentFamily;      // Current family on the lot (Person array here!)
    /* 0x18 */ void*    pHouseData_18;       // Some house data (global at 0xE07194)
    /* 0x1C */ void*    pCurrentLotData;     // Current lot info (global at 0xE07198)
    /* 0x20 */ uint8_t  _padding_20[0x4A];   // Gap: 0x6A - 0x20 = 0x4A
    /* 0x6A */ uint16_t wExpansionPackFlags; // Bitmask of installed expansion packs
    // Additional fields exist but are not yet mapped
} HouseManager;

// Global pointer address
#define G_PGAMEMANAGER_ADDR 0x00E06C24

// Related global pointers (set during InitializeGameSystems)
#define G_PHOUSEDATA_0X18_ADDR   0x00E07194  // HouseManager->pHouseData_18
#define G_PCURRENTLOT_ADDR       0x00E07198  // HouseManager->pCurrentLotData
#define G_PCURRENTFAMILY_ADDR    0x00E06C2C  // Same as HouseManager->pCurrentFamily

/**
 * Helper macros for accessing game structures
 */
#define g_pGameManager (*(GameManager**)G_PGAMEMANAGER_ADDR)
#define g_pCurrentFamily (*(Family**)G_PCURRENTFAMILY_ADDR)

/**
 * Check if an expansion pack is installed
 */
#define HAS_EXPANSION(flags, pack) (((flags) & (pack)) != 0)

/**
 * Expansion pack detection strings used in InitializeGameSystems:
 * 
 * Ranger.iff  -> Livin' Large
 * Ranger2.iff -> House Party
 * Ranger3.iff -> Hot Date
 * Ranger4.iff -> Vacation
 * RangerD.iff -> Deluxe
 * Ranger5.iff -> Unleashed
 * Ranger6.iff -> Superstar
 * Ranger7.iff -> Makin' Magic
 * 
 * Detection files:
 * ./expansionpack/xpack.hot           -> Livin' Large
 * ./expansionshared/sound/houseparty.hot -> House Party
 * ./expansionshared/sound/HotDate.hot    -> Hot Date
 * ./expansionshared/sound/vacsnd.hot     -> Vacation
 * ./expansionpack5/sound/sep5snds.hot    -> Unleashed
 */

/**
 * IdentityData Structure
 *
 * Contains identity information for a Sim, including their ID.
 * Based on decompilation: GetPersonId returns *(int *)(*(int *)(person + 0x60) + 0x1c)
 */
typedef struct IdentityData {
    /* 0x00 */ uint8_t  _padding[0x1C];
    /* 0x1C */ uint32_t id;           // Unique identifier for this Sim
    // Additional fields exist but are not yet mapped
} IdentityData;

/**
 * Sim Structure (for GetPersonId)
 *
 * This is the object that GetPersonId expects. It contains the identity data pointer.
 * GetPersonId accesses: [this + 0x60] -> IdentityData -> [+0x1C] -> id
 *
 * This structure is accessed via FamilyMember->pSim (at offset 0x120 in FamilyMember).
 *
 * Name location discovered via CheatEngine:
 *   Sim at 0x27F3FB88, "Michael" at 0x27F3FBB4 -> offset 0x2C
 */
typedef struct Sim {
    /* 0x00 */ uint8_t       _padding_00[0x2C];
    /* 0x2C */ char          name[52];        // Sim's first name (embedded string, ~52 bytes to 0x60)
    /* 0x60 */ IdentityData* pIdentityData;   // Pointer to identity information
    // Additional fields exist but are not yet mapped
} Sim;

/**
 * FamilyMember Structure (what's in the Family array)
 *
 * The Family array at Family+0x80/0x84 contains pointers to FamilyMember structures,
 * NOT direct Person/Sim pointers.
 *
 * To get the Sim for GetPersonId, access FamilyMember->pSim at offset 0x120.
 *
 * Confirmed offsets from Ghidra:
 * - 0x84:  positionLotId (ushort, from Sim_HandleLotTransition) - lot from current position
 * - 0x114: flags (bit 1 = selected, used by FUN_0052e600)
 * - 0x120: pSim pointer (Sim* for GetPersonId, name is at Sim+0x2C)
 * - 0x618: flags (bit 0 = inactive, from GetVisitorSimCount)
 * - 0x638: flags (bit 0 = hidden, from GetVisitorSimCount)
 * - 0xB78: lotId (ushort) - lot ID used by GetVisitorSimCount for filtering
 *          Value 0 typically means "home lot" for residential families
 *
 * Motive values are stored as floats, typically ranging from -100 to +100.
 */
typedef struct FamilyMember {
    /* 0x000 */ uint8_t  _padding_000[0x84];
    /* 0x084 */ uint16_t positionLotId;      // Lot ID from current position (Sim_HandleLotTransition)
    /* 0x086 */ uint8_t  _padding_086[0x8E]; // Gap: 0x114 - 0x86 = 0x8E
    /* 0x114 */ uint32_t flags_114;          // bit 1 = selected/controllable (Family_GetSelectedMember at 0x0052e600)
    /* 0x118 */ uint8_t  _padding_118[0x8];
    /* 0x120 */ Sim*     pSim;               // Pointer to Sim structure for GetPersonId
    /* 0x124 */ uint8_t  _padding_124[0x4F4];// Gap: 0x618 - 0x124 = 0x4F4
    /* 0x618 */ uint8_t  flags_618;          // bit 0 = inactive (GetVisitorSimCount filtering)
    /* 0x619 */ uint8_t  _padding_619[0x1F]; // Gap: 0x638 - 0x619 = 0x1F
    /* 0x638 */ uint8_t  flags_638;          // bit 0 = hidden (GetVisitorSimCount filtering)
    /* 0x639 */ uint8_t  _padding_639[0x157];// Gap: 0x790 - 0x639 = 0x157
    /* 0x790 */ float    motiveArray[3];     // Motive array base (indexed by Sim_CalculateOverallMood)
    /* 0x79C */ float    motive_Overall;     // Calculated overall mood (written by Sim_CalculateOverallMood)
    /* 0x7A0 */ uint8_t  _padding_7A0[0x4];
    // Motive order verified from SimLog header (FUN_006079a0) + RecordSimLogEntry:
    //   Mood, Energy, Comfort, Hunger, Hygiene, Bladder, Room, Social, Fun
    /* 0x7A4 */ float    motive_Energy;      // Energy level
    /* 0x7A8 */ float    motive_Comfort;     // Physical comfort level
    /* 0x7AC */ float    motive_Hunger;      // How hungry the Sim is
    /* 0x7B0 */ float    motive_Hygiene;     // Cleanliness level
    /* 0x7B4 */ float    motive_Bladder;     // Bladder fullness
    /* 0x7B8 */ uint8_t  _padding_7B8[0xC];  // Gap: 0x7C4 - 0x7B8 = 0xC (12 bytes)
    /* 0x7C4 */ float    motive_Room;        // Environment/room quality satisfaction
    /* 0x7C8 */ float    motive_Social;      // Social interaction need
    /* 0x7CC */ float    motive_Fun;         // Entertainment/fun need
    /* 0x7D0 */ uint8_t  _padding_7D0[0x3A8];// Gap to lotId: 0xB78 - 0x7D0 = 0x3A8
    /* 0xB78 */ uint16_t lotId;              // Lot ID (used by GetVisitorSimCount), 0 = home lot
    // Additional fields exist but are not yet mapped
} FamilyMember;

// Person is an alias for FamilyMember (backwards compatibility)
typedef FamilyMember Person;

/**
 * Family Structure
 *
 * Represents a family/household on a lot. Contains the array of FamilyMember pointers
 * for Sims currently on the lot.
 *
 * Accessed via: HouseManager+0x14 (also global g_pCurrentFamily at 0xE06C2C)
 * Based on GetVisitorSimCount which iterates: Family+0x80 to Family+0x84
 *
 * NOTE: The array contains FamilyMember* pointers, NOT direct Sim* pointers.
 * To get the Sim for GetPersonId, access FamilyMember->pSim (offset 0x120).
 */
typedef struct Family {
    /* 0x00 */ uint8_t        _padding_00[0x80];
    /* 0x80 */ FamilyMember** membersStart;  // Start of FamilyMember* array for this family/lot
    /* 0x84 */ FamilyMember** membersEnd;    // End of FamilyMember* array (one past last element)
    // Additional fields exist but are not yet mapped
} Family;

/**
 * PersonManager Structure
 *
 * IMPORTANT: This is a GLOBAL person registry, NOT the active lot persons!
 * For iterating persons on the current lot, use:
 *   GameManager->pHouseManager->pCurrentFamily->personsStart/personsEnd
 *
 * PersonManager contains:
 * - A person array at 0x20/0x24 (used by IteratePersons for global iteration)
 * - A hash map at 0x1260 for ID-based lookup (used by FindPersonById)
 */
typedef struct PersonManager {
    /* 0x00 */ uint8_t  _padding_00[0x20];
    /* 0x20 */ Person** personsStart;        // Start of global Person* array
    /* 0x24 */ Person** personsEnd;          // End of global Person* array
    /* 0x28 */ uint8_t  _padding_28[0x1238]; // Gap to hash map
    /* 0x1260 */ void*  pIdHashMap;          // Hash map for FindPersonById (FNV-1a hash)
} PersonManager;

/**
 * Get Person ID from a Sim pointer
 *
 * Follows: Sim+0x60 -> IdentityData+0x1C -> id
 * Based on decompilation: return *(int *)(*(int *)(sim + 0x60) + 0x1c);
 *
 * NOTE: The Sim pointer must be extracted from FamilyMember->pSim (offset 0x120).
 */
static inline uint32_t GetSimId(Sim* sim) {
    if (sim == nullptr) {
        return 0;
    }
    IdentityData* identity = sim->pIdentityData;
    if (identity == nullptr) {
        return 0;
    }
    return identity->id;
}

/**
 * Get Person ID from a FamilyMember pointer
 *
 * Extracts the Sim at offset 0x120, then gets the ID from Sim->pIdentityData.
 * This is how the game internally calls GetPersonId after extracting [member + 0x120].
 */
static inline uint32_t GetPersonId(FamilyMember* member) {
    if (member == nullptr || member->pSim == nullptr) {
        return 0;
    }
    return GetSimId(member->pSim);
}

#endif // GAMEMANAGER_H