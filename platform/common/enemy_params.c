/* The parameters and sensors of the field enemies' behaviours. Only the scripts know where they are, so they are
 * turned into the port's byte order when a script sets them. Only for big-endian ports. */

#include "global.h"

#ifdef BIG_ENDIAN_PORT

#include "platform/rom_data.h"
#include "field/enemies/anuboo_gritty_goomba.h"
#include "field/enemies/beanie_dry_bones.h"
#include "field/enemies/blooper_sand_cheep.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/enemies/flies.h"
#include "field/enemies/goomdiver_starkiss.h"
#include "field/enemies/gunner_guy_boo_magikoopa.h"
#include "field/enemies/ice_snifit_glurp.h"
#include "field/enemies/laser_snifit_virus.h"
#include "field/enemies/pestnut_chuck_guy.h"
#include "field/enemies/spiny.h"
#include "field/enemies/sworm.h"
#include "field/enemies/troopea_and_others.h"
#include "field/overlay_obj.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"

/* The first groups of values are WanderParams or PackedWanderParams, or they are only in the struct. */
enum WanderKind
{
    NO_WANDER,
    WIDE,
    PACKED
};

/* Sensors of another form than a fixed number of halfwords */
enum SensorKind
{
    SENSOR_AREA = 100, /* a byte of flags, then the box */
    SENSOR_PATH,
    SENSOR_GUARD,
    SENSOR_PARATROOPEA,
    SENSOR_SHARPEA,
    SENSOR_LAKIPEA
};

#define BOX_NUMBERS 4

struct BehaviourData
{
    EnemyState start;
    const u32 *params; /* the number of the type, NULL: none but the groups */
    u8 wander;
    u8 second; /* the kind of further groups, and where they are */
    u8 secondAt;
    u8 sensor; /* its halfwords or enum SensorKind */
};

/* gRomTypeOf_*: written by tools/port/tables.py for the types that are asked for */
#define TYPE(name) extern const u32 gRomTypeOf_##name
TYPE(AnubooParams);
TYPE(BeanieParams);
TYPE(BlooperParams);
TYPE(BobOmbParams);
TYPE(BooParams);
TYPE(CheepCheepParams);
TYPE(ChuckGuyParams);
TYPE(DiveParams);
TYPE(GlurpParams);
TYPE(GoomdiverParams);
TYPE(GrittyGoombaParams);
TYPE(HuntParams);
TYPE(IceSnifitParams);
TYPE(LakipeaParams);
TYPE(MagikoopaParams);
TYPE(ParabeanieParams);
TYPE(ParatroopeaParams);
TYPE(SandCheepParams);
TYPE(SharpeaParams);
TYPE(SpinyParams);
TYPE(StarkissParams);
TYPE(TanoombaParams);
TYPE(TroopeaParams);
TYPE(VirusParams);

#define FLY_CHASE_AT 42 /* super_fly_enter_chase */

static const struct BehaviourData sBehaviours[] = {
    {spiny_wanderer_start, NULL, WIDE, NO_WANDER, 0, SENSOR_AREA},
    {spiny_walker_start, NULL, WIDE, NO_WANDER, 0, SENSOR_PATH},
    {fighter_fly_start, NULL, WIDE, NO_WANDER, 0, 4},
    {super_fly_start, NULL, WIDE, WIDE, FLY_CHASE_AT, 4},
    {beanie_start, &gRomTypeOf_BeanieParams, PACKED, PACKED, OFFSET_OF(struct BeanieParams, glide), 4},
    {beanie_zone_start, &gRomTypeOf_BeanieParams, PACKED, PACKED, OFFSET_OF(struct BeanieParams, glide), 8},
    {dry_bones_start, &gRomTypeOf_HuntParams, PACKED, PACKED, OFFSET_OF(struct HuntParams, chase), 4},
    {dry_bones_zone_start, &gRomTypeOf_HuntParams, PACKED, PACKED, OFFSET_OF(struct HuntParams, chase), 8},
    {sworm_start, NULL, PACKED, NO_WANDER, 0, 4},
    {parabeanie_start, &gRomTypeOf_ParabeanieParams, WIDE, NO_WANDER, 0, 4},
    {lakipea_start, &gRomTypeOf_LakipeaParams, NO_WANDER, NO_WANDER, 0, SENSOR_LAKIPEA},
    {sharpea_start, &gRomTypeOf_SharpeaParams, WIDE, NO_WANDER, 0, SENSOR_SHARPEA},
    {sharpea_held_start, &gRomTypeOf_SharpeaParams, WIDE, NO_WANDER, 0, SENSOR_SHARPEA},
    {tanoomba_start, &gRomTypeOf_TanoombaParams, WIDE, NO_WANDER, 0, 4},
    {bob_omb_start, &gRomTypeOf_BobOmbParams, WIDE, NO_WANDER, 0, 4},
    {troopea_start, &gRomTypeOf_TroopeaParams, WIDE, NO_WANDER, 0, SENSOR_GUARD},
    {paratroopea_start, &gRomTypeOf_ParatroopeaParams, WIDE, NO_WANDER, 0, SENSOR_PARATROOPEA},
    {spiny_start, &gRomTypeOf_SpinyParams, WIDE, WIDE, OFFSET_OF(struct SpinyParams, chaseGroups), 4},
    {pestnut_start, &gRomTypeOf_HuntParams, PACKED, WIDE, OFFSET_OF(struct HuntParams, chase), 15},
    {chuck_guy_start, &gRomTypeOf_ChuckGuyParams, WIDE, NO_WANDER, 0, 4},
    {laser_snifit_start, &gRomTypeOf_HuntParams, PACKED, WIDE, OFFSET_OF(struct HuntParams, chase), 4},
    {virus_start, &gRomTypeOf_VirusParams, WIDE, NO_WANDER, 0, 4},
    {gritty_goomba_start, &gRomTypeOf_GrittyGoombaParams, WIDE, NO_WANDER, 0, SENSOR_GUARD},
    {anuboo_start, &gRomTypeOf_AnubooParams, NO_WANDER, NO_WANDER, 0, 4},
    {goomdiver_start, &gRomTypeOf_GoomdiverParams, WIDE, NO_WANDER, 0, 4},
    {cheep_cheep_start, &gRomTypeOf_CheepCheepParams, WIDE, NO_WANDER, 0, 4},
    {blooper_start, &gRomTypeOf_BlooperParams, WIDE, NO_WANDER, 0, 6},
    {drifter_start, NULL, WIDE, NO_WANDER, 0, 12},
    {hidden_blooper_start, &gRomTypeOf_DiveParams, NO_WANDER, NO_WANDER, 0, 12},
    {starkiss_start, &gRomTypeOf_StarkissParams, WIDE, NO_WANDER, 0, 4},
    {buried_fish_start, &gRomTypeOf_SandCheepParams, WIDE, NO_WANDER, 0, 5},
    {ice_snifit_start, &gRomTypeOf_IceSnifitParams, WIDE, NO_WANDER, 0, 4},
    {ice_snifit_start_standing, &gRomTypeOf_IceSnifitParams, WIDE, NO_WANDER, 0, 4},
    {glurp_start, &gRomTypeOf_GlurpParams, NO_WANDER, NO_WANDER, 0, 12},
    {gunner_guy_start, NULL, NO_WANDER, NO_WANDER, 0, 4},
    {magikoopa_start, &gRomTypeOf_MagikoopaParams, WIDE, NO_WANDER, 0, 13},
    {boo_start, &gRomTypeOf_BooParams, NO_WANDER, NO_WANDER, 0, 14},
    {enemy_mode_plain_wander, NULL, WIDE, NO_WANDER, 0, 4},
    {enemy_mode_axis_chaser, NULL, WIDE, NO_WANDER, 0, 4},
    {wanderer_start_2, NULL, WIDE, NO_WANDER, 0, 0},
};

static u16 number_at(u32 address)
{
    return rom_data_read_word(address);
}

/* As enemy_load_wander and enemy_load_packed_wander read them */
static u32 swap_groups(u32 address, u32 kind)
{
    u32 groups = number_at(address);
    u32 numbers = 1;

    if (groups & WANDER_WAIT)
        numbers += 4;
    if (kind == WIDE && groups & WANDER_SPEED)
        numbers += 4;
    rom_data_swap(address, numbers);
    address += numbers * 2;

    if (kind == PACKED)
        return address + (groups & WANDER_SPEED ? 4 : 0) + (groups & WANDER_ANIM_SPEED ? 4 : 0);

    if (groups & WANDER_ANIM_SPEED)
        address += 4;
    numbers = (groups & WANDER_JUMP_SPEED ? 4 : 0) + (groups & WANDER_JUMP_GRAVITY ? 4 : 0);
    rom_data_swap(address, numbers);
    return address + numbers * 2;
}

static void swap_sensor(u32 address, u32 kind)
{
    switch (kind)
    {
    case SENSOR_AREA:
        rom_data_swap(address + 2, BOX_NUMBERS);
        break;
    case SENSOR_PATH:
        rom_data_swap(address + 2, 1 + 2 * number_at(address + 2));
        break;
    case SENSOR_GUARD:
        rom_data_swap(address, BOX_NUMBERS + 1 + (number_at(address + 8) != 0 ? BOX_NUMBERS : 0));
        break;
    case SENSOR_PARATROOPEA:
        rom_data_swap(address, BOX_NUMBERS + 2 + (rom_data_read_word(address + 8) != 0 ? BOX_NUMBERS : 0));
        break;
    case SENSOR_SHARPEA:
        rom_data_swap(address, BOX_NUMBERS + 1);
        if (number_at(address + 8) != 0)
            rom_data_swap(address + 12, BOX_NUMBERS * (number_at(address + 10) >> 8));
        break;
    case SENSOR_LAKIPEA:
        rom_data_swap(address + 2, BOX_NUMBERS * (number_at(address) >> 8));
        break;
    default:
        rom_data_swap(address, kind);
        break;
    }
}

/* Some Sharpeas have only a box, and the ROM reads on into the sensor of the next enemy, where it finds no
 * barriers. Such a one gets its own copy, since the next sensor is converted as something else. */
static void *copy_sharpea_box(u32 address)
{
    static struct SharpeaSensor sCopies[16];
    static u32 sNext;
    struct SharpeaSensor *copy = &sCopies[sNext++ % ARRAY_COUNT(sCopies)];

    copy->home.left = number_at(address);
    copy->home.top = number_at(address + 2);
    copy->home.right = number_at(address + 4);
    copy->home.bottom = number_at(address + 6);
    copy->hasBarriers = number_at(address + 8);
    copy->sibling = number_at(address + 10);
    copy->barrierCount = 0;
    return copy;
}

/* A Lakipea has no boxes: the ROM reads on into the parameters of its Sharpeas, which are of another type. */
static void *copy_lakipea_params(u32 address)
{
    static struct LakipeaParams sCopies[16];
    static u32 sNext;
    struct LakipeaParams *copy = &sCopies[sNext++ % ARRAY_COUNT(sCopies)];

    rom_data_convert_as(copy, address, gRomTypeOf_LakipeaParams);
    return copy;
}

void enemy_params_convert(struct FieldObjAi *ai)
{
    /* The hidden Blooper has the parameters of the other one, but reads them as another type. */
    static u8 sHiddenBlooper[sizeof(struct DiveParams)] ALIGNED(4);
    u32 params = (u32)ai->rec;
    u32 i;

    for (i = 0; i < ARRAY_COUNT(sBehaviours); i++)
    {
        const struct BehaviourData *data = &sBehaviours[i];

        if (data->start != ai->state)
            continue;

        if (data->sensor == SENSOR_SHARPEA && number_at((u32)ai->sensor + 10) >> 8 == 0)
            ai->sensor = copy_sharpea_box((u32)ai->sensor);
        else if (data->sensor != 0)
            swap_sensor((u32)ai->sensor, data->sensor);

        if (ai->state == hidden_blooper_start)
        {
            rom_data_convert_as(sHiddenBlooper, params, *data->params);
            ai->rec = sHiddenBlooper;
            return;
        }

        if (ai->state == lakipea_start)
        {
            ai->rec = copy_lakipea_params(params);
            return;
        }

        if (ai->state == gunner_guy_start)
        {
            /* no code names struct GunnerGuyParams, so it has no number */
            rom_data_swap(params + OFFSET_OF(struct GunnerGuyParams, speed), 4);
            rom_data_swap(params + OFFSET_OF(struct GunnerGuyParams, shotSpeed), 12);
        }
        if (data->params != NULL)
            rom_data_convert_as(ai->rec, params, *data->params);
        if (data->wander != NO_WANDER)
        {
            u32 end = swap_groups(params, data->wander);

            if (ai->state == sworm_start)
                rom_data_swap(end, 4); /* sworm_load_orbit */
        }
        if (data->second != NO_WANDER)
            swap_groups(params + data->secondAt, data->second);
        return;
    }
}

#endif
