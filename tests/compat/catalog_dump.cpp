#include <cstdio>
#include <cstddef>
// Dump all statically initialized tables for the independent pre-migration hash check.
#include "data_tables.cpp"
#include "text_strings.cpp"
#include "text_messages.cpp"
#include "text_planets.cpp"
#include "text_tutorial.cpp"
// Reconstruct only the historical table images whose runtime fields expanded.
// Golden hashes remain frozen; this is independent of native field offsets.
#include <array>
#include <cstdlib>
#include <span>
#include <vector>
static void Append(std::vector<std::byte> &rgb, std::span<const std::byte> part) {
    rgb.insert(rgb.end(), part.begin(), part.end());
}
static void AppendWord(std::vector<std::byte> &rgb, std::uint16_t w) {
    rgb.push_back(static_cast<std::byte>(w));
    rgb.push_back(static_cast<std::byte>(w >> 8));
}
static void AppendHistorical(std::vector<std::byte> &rgb, const HULDEF &v) {
    Append(rgb, std::as_bytes(std::span(&v.hul, 1)));
    AppendWord(rgb, v.init | (v.imdAttack << 6) | (v.imdCategory << 10) | (v.unused << 14));
    AppendWord(rgb, v.wrcCargo);
    Append(rgb, std::as_bytes(std::span(v.rgbrc)));
}
static void AppendHistorical(std::vector<std::byte> &rgb, const SHDEF &v) {
    Append(rgb, std::as_bytes(std::span(&v.hul, 1)));
    AppendWord(rgb, v.det | (v.fInclude << 8) | (v.fFree << 9) | (v.ishdef << 10) | (v.fGift << 15));
    Append(rgb, std::as_bytes(std::span(&v, 1)).subspan(offsetof(SHDEF, turn)));
}
static void AppendHistorical(std::vector<std::byte> &rgb, const BTLPLAN &v) {
    AppendWord(rgb, v.iplr | (v.iplan << 4) | (v.mdTactic << 8) | (v.unused1 << 12) | (v.fDelete << 14) | (v.fDumpCargo << 15));
    AppendWord(rgb, v.mdTarget1 | (v.mdTarget2 << 4) | (v.iplrAttack << 8) | (v.unused2 << 13));
    Append(rgb, std::as_bytes(std::span(v.szName)));
}
static void AppendHistorical(std::vector<std::byte> &rgb, const PLAYER &v) {
    std::array<std::byte, cbWirePlayer> encoded{};
    if (!FEncodePlayer(v, encoded)) std::abort();
    Append(rgb, encoded);
}
static void AppendHistorical(std::vector<std::byte> &rgb, const AIPART &v) {
    AppendWord(rgb, v.ibit | (v.iItem << 4) | (v.cItem << 9) | (v.fRandom << 13));
}
template<class T, std::size_t N> static void AppendHistorical(std::vector<std::byte> &rgb, const T (&table)[N]) {
    for (const auto &v : table) {
        if constexpr (!std::is_array_v<T>) { if (!v.FValidFields()) std::abort(); }
        AppendHistorical(rgb, v);
    }
}
template<class T, std::size_t N> static void DumpHistorical(const char *name, const T (&table)[N]) {
    std::vector<std::byte> rgb;
    for (const auto &v : table) {
        if constexpr (!std::is_array_v<T>) { if (!v.FValidFields()) std::abort(); }
        AppendHistorical(rgb, v);
    }
    std::printf("%s %zu ", name, rgb.size());
    for (auto b : rgb) std::printf("%02x", std::to_integer<unsigned>(b));
    std::puts("");
}
int main(void) {
DumpHistorical("rghuldef", rghuldef);
DumpHistorical("rgshdefSBT", rgshdefSBT);
DumpHistorical("rgshdefT", rgshdefT);
DumpHistorical("rghuldefSB", rghuldefSB);
printf("rgengine %zu ",sizeof(rgengine)); for(size_t i=0;i<sizeof(rgengine);i++) printf("%02x",((unsigned char*)rgengine)[i]); puts("");
printf("rgarmor %zu ",sizeof(rgarmor)); for(size_t i=0;i<sizeof(rgarmor);i++) printf("%02x",((unsigned char*)rgarmor)[i]); puts("");
printf("rgscanner %zu ",sizeof(rgscanner)); for(size_t i=0;i<sizeof(rgscanner);i++) printf("%02x",((unsigned char*)rgscanner)[i]); puts("");
printf("rgshield %zu ",sizeof(rgshield)); for(size_t i=0;i<sizeof(rgshield);i++) printf("%02x",((unsigned char*)rgshield)[i]); puts("");
printf("rgspecialE %zu ",sizeof(rgspecialE)); for(size_t i=0;i<sizeof(rgspecialE);i++) printf("%02x",((unsigned char*)rgspecialE)[i]); puts("");
printf("rgspecialM %zu ",sizeof(rgspecialM)); for(size_t i=0;i<sizeof(rgspecialM);i++) printf("%02x",((unsigned char*)rgspecialM)[i]); puts("");
printf("rgmines %zu ",sizeof(rgmines)); for(size_t i=0;i<sizeof(rgmines);i++) printf("%02x",((unsigned char*)rgmines)[i]); puts("");
printf("rgmining %zu ",sizeof(rgmining)); for(size_t i=0;i<sizeof(rgmining);i++) printf("%02x",((unsigned char*)rgmining)[i]); puts("");
printf("rgplanetary %zu ",sizeof(rgplanetary)); for(size_t i=0;i<sizeof(rgplanetary);i++) printf("%02x",((unsigned char*)rgplanetary)[i]); puts("");
printf("rgterra %zu ",sizeof(rgterra)); for(size_t i=0;i<sizeof(rgterra);i++) printf("%02x",((unsigned char*)rgterra)[i]); puts("");
printf("rgbomb %zu ",sizeof(rgbomb)); for(size_t i=0;i<sizeof(rgbomb);i++) printf("%02x",((unsigned char*)rgbomb)[i]); puts("");
printf("rgtorp %zu ",sizeof(rgtorp)); for(size_t i=0;i<sizeof(rgtorp);i++) printf("%02x",((unsigned char*)rgtorp)[i]); puts("");
printf("rgbeam %zu ",sizeof(rgbeam)); for(size_t i=0;i<sizeof(rgbeam);i++) printf("%02x",((unsigned char*)rgbeam)[i]); puts("");
printf("rgspecialSB %zu ",sizeof(rgspecialSB)); for(size_t i=0;i<sizeof(rgspecialSB);i++) printf("%02x",((unsigned char*)rgspecialSB)[i]); puts("");
DumpHistorical("rgbtlplanT", rgbtlplanT);
DumpHistorical("vrgplrDef", vrgplrDef);
DumpHistorical("vrgplrComp", vrgplrComp);
printf("vrgcAiParts %zu ",sizeof(vrgcAiParts)); for(size_t i=0;i<sizeof(vrgcAiParts);i++) printf("%02x",((unsigned char*)vrgcAiParts)[i]); puts("");
DumpHistorical("vrgAiParts", vrgAiParts);
printf("vrgAiRobotoidResOrder %zu ",sizeof(vrgAiRobotoidResOrder)); for(size_t i=0;i<sizeof(vrgAiRobotoidResOrder);i++) printf("%02x",((unsigned char*)vrgAiRobotoidResOrder)[i]); puts("");
printf("vrgAiTurinDroneResOrder %zu ",sizeof(vrgAiTurinDroneResOrder)); for(size_t i=0;i<sizeof(vrgAiTurinDroneResOrder);i++) printf("%02x",((unsigned char*)vrgAiTurinDroneResOrder)[i]); puts("");
printf("vrgAiISResOrder %zu ",sizeof(vrgAiISResOrder)); for(size_t i=0;i<sizeof(vrgAiISResOrder);i++) printf("%02x",((unsigned char*)vrgAiISResOrder)[i]); puts("");
printf("vrgAiMacintiResOrder %zu ",sizeof(vrgAiMacintiResOrder)); for(size_t i=0;i<sizeof(vrgAiMacintiResOrder);i++) printf("%02x",((unsigned char*)vrgAiMacintiResOrder)[i]); puts("");
printf("vrgAiCybertronResOrder %zu ",sizeof(vrgAiCybertronResOrder)); for(size_t i=0;i<sizeof(vrgAiCybertronResOrder);i++) printf("%02x",((unsigned char*)vrgAiCybertronResOrder)[i]); puts("");
printf("vrgTDAip %zu ",sizeof(vrgTDAip)); for(size_t i=0;i<sizeof(vrgTDAip);i++) printf("%02x",((unsigned char*)vrgTDAip)[i]); puts("");
printf("vrgTDIshAip %zu ",sizeof(vrgTDIshAip)); for(size_t i=0;i<sizeof(vrgTDIshAip);i++) printf("%02x",((unsigned char*)vrgTDIshAip)[i]); puts("");
printf("vrgRobAip %zu ",sizeof(vrgRobAip)); for(size_t i=0;i<sizeof(vrgRobAip);i++) printf("%02x",((unsigned char*)vrgRobAip)[i]); puts("");
printf("vrgRobIshAip %zu ",sizeof(vrgRobIshAip)); for(size_t i=0;i<sizeof(vrgRobIshAip);i++) printf("%02x",((unsigned char*)vrgRobIshAip)[i]); puts("");
printf("vrgISAip %zu ",sizeof(vrgISAip)); for(size_t i=0;i<sizeof(vrgISAip);i++) printf("%02x",((unsigned char*)vrgISAip)[i]); puts("");
printf("vrgISIshAip %zu ",sizeof(vrgISIshAip)); for(size_t i=0;i<sizeof(vrgISIshAip);i++) printf("%02x",((unsigned char*)vrgISIshAip)[i]); puts("");
printf("vrgMacAip %zu ",sizeof(vrgMacAip)); for(size_t i=0;i<sizeof(vrgMacAip);i++) printf("%02x",((unsigned char*)vrgMacAip)[i]); puts("");
printf("vrgMacIshAip %zu ",sizeof(vrgMacIshAip)); for(size_t i=0;i<sizeof(vrgMacIshAip);i++) printf("%02x",((unsigned char*)vrgMacIshAip)[i]); puts("");
printf("vrgCyberAip %zu ",sizeof(vrgCyberAip)); for(size_t i=0;i<sizeof(vrgCyberAip);i++) printf("%02x",((unsigned char*)vrgCyberAip)[i]); puts("");
printf("vrgCyberIshAip %zu ",sizeof(vrgCyberIshAip)); for(size_t i=0;i<sizeof(vrgCyberIshAip);i++) printf("%02x",((unsigned char*)vrgCyberIshAip)[i]); puts("");
printf("vrgSBAip %zu ",sizeof(vrgSBAip)); for(size_t i=0;i<sizeof(vrgSBAip);i++) printf("%02x",((unsigned char*)vrgSBAip)[i]); puts("");
printf("acSTR %zu ",sizeof(acSTR)); for(size_t i=0;i<sizeof(acSTR);i++) printf("%02x",((unsigned char*)acSTR)[i]); puts("");
printf("aSTRCmpr %zu ",sizeof(aSTRCmpr)); for(size_t i=0;i<sizeof(aSTRCmpr);i++) printf("%02x",((unsigned char*)aSTRCmpr)[i]); puts("");
printf("aiSTRChunkOffset %zu ",sizeof(aiSTRChunkOffset)); for(size_t i=0;i<sizeof(aiSTRChunkOffset);i++) printf("%02x",((unsigned char*)aiSTRChunkOffset)[i]); puts("");
printf("rgSTRLookupTable %zu ",sizeof(rgSTRLookupTable)); for(size_t i=0;i<sizeof(rgSTRLookupTable);i++) printf("%02x",((unsigned char*)rgSTRLookupTable)[i]); puts("");
printf("rgcMsgArgs %zu ",sizeof(rgcMsgArgs)); for(size_t i=0;i<sizeof(rgcMsgArgs);i++) printf("%02x",((unsigned char*)rgcMsgArgs)[i]); puts("");
printf("acMSG %zu ",sizeof(acMSG)); for(size_t i=0;i<sizeof(acMSG);i++) printf("%02x",((unsigned char*)acMSG)[i]); puts("");
printf("aMSGCmpr %zu ",sizeof(aMSGCmpr)); for(size_t i=0;i<sizeof(aMSGCmpr);i++) printf("%02x",((unsigned char*)aMSGCmpr)[i]); puts("");
printf("aiMSGChunkOffset %zu ",sizeof(aiMSGChunkOffset)); for(size_t i=0;i<sizeof(aiMSGChunkOffset);i++) printf("%02x",((unsigned char*)aiMSGChunkOffset)[i]); puts("");
printf("rgMSGLookupTable %zu ",sizeof(rgMSGLookupTable)); for(size_t i=0;i<sizeof(rgMSGLookupTable);i++) printf("%02x",((unsigned char*)rgMSGLookupTable)[i]); puts("");
printf("acPN %zu ",sizeof(acPN)); for(size_t i=0;i<sizeof(acPN);i++) printf("%02x",((unsigned char*)acPN)[i]); puts("");
printf("aPNCmpr %zu ",sizeof(aPNCmpr)); for(size_t i=0;i<sizeof(aPNCmpr);i++) printf("%02x",((unsigned char*)aPNCmpr)[i]); puts("");
printf("aiPNChunkOffset %zu ",sizeof(aiPNChunkOffset)); for(size_t i=0;i<sizeof(aiPNChunkOffset);i++) printf("%02x",((unsigned char*)aiPNChunkOffset)[i]); puts("");
printf("rgPNLookupTable %zu ",sizeof(rgPNLookupTable)); for(size_t i=0;i<sizeof(rgPNLookupTable);i++) printf("%02x",((unsigned char*)rgPNLookupTable)[i]); puts("");
printf("acTUT %zu ",sizeof(acTUT)); for(size_t i=0;i<sizeof(acTUT);i++) printf("%02x",((unsigned char*)acTUT)[i]); puts("");
printf("aTUTCmpr %zu ",sizeof(aTUTCmpr)); for(size_t i=0;i<sizeof(aTUTCmpr);i++) printf("%02x",((unsigned char*)aTUTCmpr)[i]); puts("");
printf("aiTUTChunkOffset %zu ",sizeof(aiTUTChunkOffset)); for(size_t i=0;i<sizeof(aiTUTChunkOffset);i++) printf("%02x",((unsigned char*)aiTUTChunkOffset)[i]); puts("");
printf("rgTUTLookupTable %zu ",sizeof(rgTUTLookupTable)); for(size_t i=0;i<sizeof(rgTUTLookupTable);i++) printf("%02x",((unsigned char*)rgTUTLookupTable)[i]); puts("");
return 0; }
