#include "standalone_mission_catalog.h"

#include <string.h>

static const StrongholdStandaloneMissionInfo missions[STRONGHOLD_STANDALONE_MISSION_COUNT] = {
    {  1u, 400u, "8 Player Mayhem.map", "8c3081114ad3b1ca474bdd6e5e36cc4824bcd041958a2ed6fdd5f70f2f861329" },
    {  2u, 400u, "8 Player - no walls.map", "b916ff6d1156e792cc79c95f33cce5c32dc7779b62e238d073fd5da140fe2191" },
    {  3u, 300u, "Need an Ally.map", "18a20fd01b28b9eed260e76ed19c6112ae377494ac04ef5eb7468aedb69ae054" },
    {  4u, 300u, "Mountain Fortress.map", "dd6c8648b04aa708936cd07178036b467b13fa1ed25a073f1617ad5e9e9747f0" },
    {  5u, 300u, "The tactician.map", "0f4c637b08e74fd6ccbec50e6a36144a2799e307946c133868b23d9297ee526d" },
    {  6u, 300u, "The four castles.map", "700e7160141414c74bd949a78722443bafaf66b8e4773083b4acac7d13ef9e52" },
    {  7u, 300u, "Wall to Wall.map", "99d95c4add960fa6b5b65147cf1fbd60b8569a88ffe13e5843c81b4a3d6dbe54" },
    {  8u, 300u, "Butterfly Island.map", "fd428f5946044662085f09293e6412f3068000f645c5970167343a2c20fd89db" },
    {  9u, 400u, "King of the Hill.map", "1afbb2a1d00fc6424b7aae9be874c2b3c0314610ee0bc64107bf4f23c053c9ee" },
    { 10u, 200u, "The Island Castle.map", "f0a3eb65fe3ed3cf0e2d85cab3f0b66adddbbd5a136421a2349177e98accae2f" },
    { 11u, 300u, "Fork in the River.map", "548a83ad9dc061d723f981f39cb45b01d14b40f850947d04e0d11594e46c477c" },
    { 12u, 400u, "Grasslands.map", "e6df6e6aef33a1a923894610afbda9e8841a16ee4cc126070b093e1b5584015b" },
    { 13u, 400u, "Fernhaven.map", "c53116266e8d13cb534c5260014f92b2f7081fd6fcc7347713b14fec28bc0b84" },
    { 14u, 300u, "Waterfall Valley.map", "85de16ce5ba7afdb773c737bdbea758de76da3715d586144e8754d40caa08bf3" },
    { 15u, 300u, "The Rat's Revenge.map", "fa12adacba242b094cea66c8f09332c5203150d933e27620f680a816b1ac2766" },
    { 16u, 400u, "The Vipers Nest.map", "ce607cc59f28031266c6dd950c0f1d07be10e9e288913e9fb1cab99b0cc75291" },
    { 17u, 300u, "The Fat Pig (oink, oink).map", "3d4589e2ab3c87f9c5758b13aed817b1603447dd0d6d73f1f740fba33a17d162" },
    { 18u, 300u, "Who's afraid of the big bad wolf.map", "d909486c02601f2f5a82f022ff9f2210c02088a52291ae47ec64b12d2dba1726" },
    { 19u, 300u, "The weak, the bad, the fat and the slippery.map", "7d975bdf8b6cc839a684e593a3a69c429283ebd89997684f31f7961023955a24" },
    { 20u, 300u, "Defending the homeland.map", "da22cdc804c40a4196fce326a3c19d3ebf8f20fa74fbce6ea69872ee5a8e5516" },
    { 21u, 200u, "A request from the King.map", "4cf1910414ebe6e6c7e4814effe318db8c91c119fd9dbcb9a435fa3effd594f7" },
    { 22u, 300u, "The Tyrant.map", "7dc854f0012c534e2a75205841de626668896646b93ea0afb31f0b147fd04848" },
    { 23u, 300u, "The Forest.map", "1f6861f3e704e700a8ef0fe12c45197131f98c1e4adda48cd9097857a1fca7ba" },
    { 24u, 300u, "Blessing the Peasants.map", "9040a31ca6755c328cc7365b618bc2c8731678bd53bda956f420c7c6e64f7b5e" },
    { 25u, 400u, "The Emerging City.map", "716aa0d880ab575236cfc4bf11e937ae5fd0a078689ebcaaae76bca8b6b049a9" }
};

uint32_t stronghold_standalone_mission_count(void)
{
    return STRONGHOLD_STANDALONE_MISSION_COUNT;
}

bool stronghold_standalone_mission_get_info(
    uint32_t index,
    StrongholdStandaloneMissionInfo *info)
{
    if (info == NULL)
        return false;
    *info = (StrongholdStandaloneMissionInfo){0};
    if (index >= STRONGHOLD_STANDALONE_MISSION_COUNT)
        return false;
    *info = missions[index];
    return true;
}

bool stronghold_standalone_mission_get_title_utf8(
    const StrongholdLocalization *localization,
    uint32_t index,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (written_bytes != NULL)
        *written_bytes = 0u;
    if (output != NULL && output_capacity != 0u)
        output[0] = '\0';
    if (localization == NULL || !localization->has_tex ||
        output == NULL || output_capacity == 0u ||
        index >= STRONGHOLD_STANDALONE_MISSION_COUNT)
        return false;
    return stronghold_localization_get_tex_utf8(
        localization,
        STRONGHOLD_STANDALONE_MISSION_TEX_SECTION,
        missions[index].title_record,
        output,
        output_capacity,
        written_bytes);
}
