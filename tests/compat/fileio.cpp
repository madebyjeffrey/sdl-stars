#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <variant>
import stars.filesystem;
#include <errno.h>
#include <limits>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <algorithm>
#define CHECK(f) do { if (!(f)) { fprintf(stderr,"line %d: %s (errno %d)\n",__LINE__,#f,errno); return 1; } } while (0)
int main(void) {
    unsigned char rgb[] = {0, 255, 26, 13, 10, 128}, out[16];
    std::uint16_t rgwOut[4];
    char szTemplate[8192], other[8192];
    std::optional<std::string> szTempDir;
    const char *dir;
    std::optional<NATIVEFILEINFO> info, opened;
    std::optional<NATIVEFILEIDENTITY> nfiTemp, nfiPath;
    errno=0;CHECK(!LNativePosition(nullptr) && errno==EBADF);
    CHECK((szTempDir = SzFilesystemTempDir()));
    dir = szTempDir->c_str();
    {
        int cEntries = 0;
        bool fCaught = false;
        const std::string szEntry = *szTempDir + "/entry";
        NATIVEFILE *pfEntry = PfNativeOpen(szEntry, NATIVEFILEMODE::writeExclusive);
        CHECK(pfEntry && ICloseNativeFile(pfEntry) == 0);
        CHECK(FNativeEnumerateDirectory(*szTempDir, [&](std::string_view) { ++cEntries; return false; }));
        CHECK(cEntries == 1);
        cEntries = 0;
        CHECK(FNativeEnumerateDirectory(*szTempDir, [&](std::string_view szName) {
            if (szName == "entry") ++cEntries;
            return true;
        }));
        CHECK(cEntries == 1);
        try {
            FNativeEnumerateDirectory(*szTempDir, [](std::string_view) -> bool { throw 7; });
        } catch (int iFailure) { fCaught = iFailure == 7; }
        CHECK(fCaught && IUnlinkNativePath(szEntry) == 0);
        CHECK(!FNativeEnumerateDirectory(*szTempDir, FNativePathEntryProc{}));
        errno = 0;
        CHECK(!FNativeEnumerateDirectory("\xff", [](std::string_view) { return true; }) && errno == EILSEQ);
    }
    {
        char szBadTemplate[]="bad-template", szInvalidTemplate[]="\xffXXXXXX", szMissingTemplate[8192];
        errno=0;CHECK(!NftNativeCreateTemp(szBadTemplate).lpfile && errno==EINVAL && !strcmp(szBadTemplate,"bad-template"));
        errno=0;CHECK(!NftNativeCreateTemp(szInvalidTemplate).lpfile && errno==EILSEQ);
        CHECK(snprintf(szMissingTemplate,sizeof(szMissingTemplate),"%s/missing/XXXXXX",szTempDir->c_str())>0);
        errno=0;CHECK(!NftNativeCreateTemp(szMissingTemplate).lpfile && errno==ENOENT);
    }
    CHECK(snprintf(szTemplate, sizeof(szTemplate), "%s/caf\xc3\xa9-XXXXXX", szTempDir->c_str()) > 0);
    const std::string szRequest(szTemplate);
    auto nft = NftNativeCreateTemp(szTemplate);
    CHECK(nft.lpfile && std::string_view(szTemplate)==szRequest && nft.szPath.size()==szRequest.size());
    const char *path = nft.szPath.c_str();
    NATIVEFILE *temp = nft.lpfile.release();
    CHECK(temp && CWriteNative(std::span{rgb}, temp) == sizeof(rgb));
    CHECK((opened = IGetNativeOpenInfo(temp)).has_value() && opened->fRegular && !opened->fDirectory && opened->cb == sizeof(rgb));
    CHECK((nfiTemp = FNativeFileIdentity(temp)));
    CHECK(ISyncNativeFile(temp) == 0 && ICloseNativeFile(temp) == 0);
    CHECK((nfiPath = FNativeFileIdentity(path)) && nfiPath->idDevice == nfiTemp->idDevice && nfiPath->idFile == nfiTemp->idFile);
    // Native path results count UTF-8 bytes, reserve the terminator and leave
    // undersized or invalid destinations untouched, even when input aliases it.
    {
        const auto szCanonicalOwned = SzCanonicalNativePath(path), szCwdOwned = SzNativeCwd();
        CHECK(szCanonicalOwned && szCwdOwned);
        const std::string &szCanonical = *szCanonicalOwned, &szCwd = *szCwdOwned;
        std::vector<char> exact(szCanonical.size()+1, '#'), shortPath(szCanonical.size(), '#');
        std::vector<char> cwd(szCwd.size()+1, '#'), shortCwd(szCwd.size(), '#');
        const std::string szPathWithSuffix = std::string{path} + "/ignored-suffix";
        const std::string_view szPathView{szPathWithSuffix.data(), std::string_view{path}.size()};
        CHECK((nfiPath = FNativeFileIdentity(szPathView)) && nfiPath->idDevice == nfiTemp->idDevice && nfiPath->idFile == nfiTemp->idFile);
        CHECK(CchCanonicalNativePath(path, std::span{exact})==szCanonical.size() && !strcmp(exact.data(),szCanonical.c_str()));
        CHECK(SzCanonicalNativePath(szPathView)==szCanonical && CchCanonicalNativePath(szPathView, std::span{exact})==szCanonical.size() && !strcmp(exact.data(),szCanonical.c_str()));
        errno=0;CHECK(!CchCanonicalNativePath(path, std::span{shortPath}) && errno==ERANGE && std::ranges::all_of(shortPath,[](char ch){return ch=='#';}));
        errno=0;CHECK(!CchCanonicalNativePath(path, std::span{exact}.first(0)) && errno==ERANGE && !strcmp(exact.data(),szCanonical.c_str()));
        CHECK(CchCanonicalNativePath(exact.data(), std::span{exact})==szCanonical.size() && !strcmp(exact.data(),szCanonical.c_str()));
        CHECK(CchNativeCwd(std::span{cwd})==szCwd.size() && !strcmp(cwd.data(),szCwd.c_str()));
        errno=0;CHECK(!CchNativeCwd(std::span{shortCwd}) && errno==ERANGE && std::ranges::all_of(shortCwd,[](char ch){return ch=='#';}));
        errno=0;CHECK(!CchCanonicalNativePath("\xff", std::span{exact}.first(1)) && errno==EILSEQ && !strcmp(exact.data(),szCanonical.c_str()));
    }
    // Native file and metadata APIs consume bounded paths without reading a
    // terminator beyond the supplied view.
    {
        const std::string szPathWithSuffix = std::string{path} + "/ignored-suffix";
        const std::string_view szPathView{szPathWithSuffix.data(), std::string_view{path}.size()};
        NATIVEFILE *pfBound = PfNativeOpen(szPathView, NATIVEFILEMODE::read);
        CHECK(pfBound && CbNativeFile(pfBound) == 6 && ICloseNativeFile(pfBound) == 0);
        CHECK((info = IGetNativeFileInfo(szPathView, NATIVELINKMODE::follow)).has_value() && info->cb == 6);
    }
    // The bound owner closes every legacy stream and retains token reuse.
    {
        NATIVEFILESESSION session;
        auto *previous = PBindNativeFileSession(&session);
        auto nfr = HfNativeOpenLegacy(path, {.mdShare = NATIVEFILESHARE::denyNone});
        int16_t hf = nfr.hf;
        CHECK(hf == 3 && !nfr.fMissing);
        unsigned char ch = 1;
        CHECK(CbNativeReadLegacy(hf, std::as_writable_bytes(std::span{&ch, 1})) == 1 && ch == 0);
        session.Close(); session.Close();
        errno = 0;
        CHECK(!CbNativeReadLegacy(hf, std::as_writable_bytes(std::span{&ch, 1})) && errno == EBADF);
        nfr = HfNativeOpenLegacy(path, {.mdShare = NATIVEFILESHARE::denyNone});
        CHECK(nfr.hf == 3 && !nfr.fMissing);
        CHECK(PBindNativeFileSession(previous) == &session);
        // The remaining token is released by the actual session destructor.
    }
    NATIVEFILE *pf = PfNativeOpen(path, NATIVEFILEMODE::readWrite);
    NATIVEFILEOWNER pftemp{nullptr, ICloseNativeFile};
    CHECK(pf && CbNativeFile(pf) == 6 && LNativePosition(pf) == 0);
    CHECK(CReadNative(std::span{rgwOut}, pf) == 3 && !memcmp(rgwOut,rgb,6) && FNativeStreamEof(pf) && !FNativeStreamError(pf));
    CHECK(CbNativeFile(pf) == 6 && LNativePosition(pf) == 6 && FNativeStreamEof(pf));
    CHECK(LSeekNativeFile(pf, 2, NATIVESEEKORIGIN::begin) >= 0 && !FNativeStreamEof(pf));
    CHECK(ChPutNativeFile(42,pf)==42 && LSeekNativeFile(pf, 2, NATIVESEEKORIGIN::begin) >= 0 && ChGetNativeFile(pf)==42);
    CHECK(ICloseNativeFile(pf)==0);
    errno=0;CHECK(!PfNativeOpen(path, NATIVEFILEMODE::writeExclusive) && errno==EEXIST);
    errno=0;CHECK(!PfNativeOpenFlags(path, {.mdAccess = static_cast<NATIVEFILEACCESS>(0)}) && errno==EINVAL);
    pf=PfNativeOpenFlags(path, {.mdAccess = NATIVEFILEACCESS::write, .fNative = true});CHECK(pf);
    CHECK(CbWriteNativeFile(pf, std::as_bytes(std::span{"Z"}).first(1))==1 && CbNativeFile(pf)==6);
    CHECK(LSeekNativeFile(pf, 2, NATIVESEEKORIGIN::begin)==2 && ITruncateNativeFile(pf,2)==0 && CbNativeFile(pf)==2);
    CHECK(LSeekNativeFile(pf, 8, NATIVESEEKORIGIN::begin)==8 && ITruncateNativeFile(pf,8)==0 && CbNativeFile(pf)==8);
    CHECK(FNativeFileIdentity(pf));CHECK(ICloseNativeFile(pf)==0);
    pf=PfNativeOpen(path, NATIVEFILEMODE::read);CHECK(pf && CReadNative(std::span{out}.first(8), pf)==8 && out[0]=='Z' && !out[7]);CHECK(ICloseNativeFile(pf)==0);
    pf=PfNativeOpen(path, NATIVEFILEMODE::writeAppend);CHECK(pf && LSeekNativeFile(pf, 0, NATIVESEEKORIGIN::begin) >= 0 && ChPutNativeFile('A',pf)=='A' && ICloseNativeFile(pf)==0);
    CHECK((info = IGetNativeFileInfo(path, NATIVELINKMODE::follow)).has_value() && info->cb==9 && info->fRegular);
    pf=PfNativeOpen(path, NATIVEFILEMODE::read);CHECK(pf && LSeekNativeFile(pf, 8, NATIVESEEKORIGIN::begin) >= 0 && ChGetNativeFile(pf)=='A');CHECK(ICloseNativeFile(pf)==0);
    // Open policies preserve creation, truncation, append positioning and
    // update access, including failed exclusive opens leaving bytes intact.
    snprintf(other,sizeof(other),"%s/modes",dir);
    pf=PfNativeOpen(other, NATIVEFILEMODE::readWriteTruncate);CHECK(pf && CbNativeFile(pf)==0 && LNativePosition(pf)==0);
    CHECK(CWriteNative(std::span{"ab"}.first(2),pf)==2 && LSeekNativeFile(pf,0,NATIVESEEKORIGIN::begin) >= 0 && ChGetNativeFile(pf)=='a');
    CHECK(ICloseNativeFile(pf)==0);
    pf=PfNativeOpen(other, NATIVEFILEMODE::readWriteAppend);CHECK(pf && LNativePosition(pf)==2);
    CHECK(LSeekNativeFile(pf,0,NATIVESEEKORIGIN::begin) >= 0 && ChGetNativeFile(pf)=='a');
    CHECK(ChPutNativeFile('Z',pf)=='Z' && CbNativeFile(pf)==3 && ICloseNativeFile(pf)==0);
    errno=0;CHECK(!PfNativeOpen(other, NATIVEFILEMODE::readWriteExclusive) && errno==EEXIST);
    pf=PfNativeOpen(other, NATIVEFILEMODE::read);CHECK(pf && CbNativeFile(pf)==3 && CReadNative(std::span{out}.first(3),pf)==3 && !memcmp(out,"abZ",3));
    CHECK(ICloseNativeFile(pf)==0 && IUnlinkNativePath(other)==0);
    errno=0;CHECK(!PfNativeOpen(other, NATIVEFILEMODE::read) && errno==ENOENT);
    errno=0;CHECK(!PfNativeOpen(other, NATIVEFILEMODE::readWrite) && errno==ENOENT);
    pf=PfNativeOpen(other, NATIVEFILEMODE::readWriteExclusive);CHECK(pf && CbNativeFile(pf)==0);
    CHECK(CWriteNative(std::span{"cd"}.first(2),pf)==2 && LSeekNativeFile(pf,0,NATIVESEEKORIGIN::begin) >= 0 && ChGetNativeFile(pf)=='c');
    CHECK(ICloseNativeFile(pf)==0 && IUnlinkNativePath(other)==0);
    pf=PfNativeOpen(other, NATIVEFILEMODE::readWriteAppend);CHECK(pf && CbNativeFile(pf)==0 && LNativePosition(pf)==0 && ChPutNativeFile('A',pf)=='A');
    CHECK(ICloseNativeFile(pf)==0 && IUnlinkNativePath(other)==0);
    errno=0;CHECK(!PfNativeOpen("\xff", static_cast<NATIVEFILEMODE>(255)) && errno==EINVAL);
    snprintf(other,sizeof(other),"%s/renamed",dir);
    CHECK(IRenameNativePath(path,other,true,false)==0);
    auto pd=PdirNativeOpen(dir);CHECK(pd);int found=0;std::optional<std::string> entry;
    while((entry=SzNativeReadDir(pd.get())))if(!strcmp(entry->c_str(),"renamed"))found++;
    CHECK(found==1 && !errno && !SzNativeReadDir(pd.get()) && !errno); pd.reset();
    pd=PdirNativeOpen(dir);CHECK(pd);
    {
        const auto szEntry=SzNativeReadDir(pd.get());CHECK(szEntry);
        errno=EBUSY;CHECK(!SzNativeReadDir(pd.get()) && !errno);
        pd.reset(); CHECK(*szEntry=="renamed");
    }
    errno=0;CHECK(!SzNativeReadDir(nullptr) && errno==EBADF);
    CHECK(IRemoveNativePath(other,false)==0 && IRemoveNativePath(dir,true)==0);
    errno=0;CHECK(!PfNativeOpen("\xff", NATIVEFILEMODE::read) && errno==EILSEQ);
    pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf && CchNativePrintf(pf,"2\nname\n7\n1234567890123\nnext\n")>0 && LSeekNativeFile(pf, 0, NATIVESEEKORIGIN::begin) >= 0);
    int version,player;long long played;char line[64];
    CHECK(CNativeScan(pf,"%d\n",&version)==1 && version==2 && CchGetNativeLine(std::span{line}, pf) && !strcmp(line,"name\n"));
    CHECK(CNativeScan(pf,"%d\n%lld\n",&player,&played)==2 && player==7 && played==1234567890123LL);
    CHECK(CchGetNativeLine(std::span{line}, pf) && !strcmp(line,"next\n"));CHECK(ICloseNativeFile(pftemp.release())==0);
    // Line IO is binary: counts include embedded NULs/newlines and a final
    // fragment is returned even after EOF. A one-byte span does not consume IO.
    {
        char szLine[5]={'#','#','#','#','#'};
        std::optional<std::string> szOwned;
        pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf);
        CHECK(CWriteNative(std::span{"A\0B\nlast"}.first(8),pf)==8 && LSeekNativeFile(pf,0,NATIVESEEKORIGIN::begin) >= 0);
        CHECK(CchGetNativeLine(std::span{szLine}.first(1), pf)==0 && !szLine[0] && szLine[1]=='#' && LNativePosition(pf)==0 && !FNativeStreamEof(pf));
        errno=0;CHECK(!CchGetNativeLine(std::span{szLine}.first(0), pf) && errno==EINVAL && LNativePosition(pf)==0);
        CHECK(CchGetNativeLine(std::span{szLine}.first(3), pf)==2 && !memcmp(szLine,"A\0\0",3) && szLine[3]=='#' && LNativePosition(pf)==2);
        CHECK(CchGetNativeLine(std::span{szLine}, pf)==2 && !strcmp(szLine,"B\n") && LNativePosition(pf)==4);
        CHECK((szOwned=SzGetNativeLine(pf)) && szOwned->size()==4 && !memcmp(szOwned->c_str(),"last\0",5) && FNativeStreamEof(pf));
        CHECK(!SzGetNativeLine(pf) && FNativeStreamEof(pf) && LNativePosition(pf)==8);
        CHECK(CchGetNativeLine(std::span{szLine}.first(1), pf)==0 && !szLine[0] && FNativeStreamEof(pf));
        CHECK(LSeekNativeFile(pf,0,NATIVESEEKORIGIN::begin) >= 0);
        CHECK((szOwned=SzGetNativeLine(pf)) && szOwned->size()==4 && !memcmp(szOwned->c_str(),"A\0B\n\0",5) && !FNativeStreamEof(pf));
        CHECK(ICloseNativeFile(pftemp.release())==0);
    }
    // Byte operations preserve counts, sentinels, EOF and seek failure state.
    {
        unsigned char bytes[8];
        pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf);
        CHECK(CbWriteNativeFile(pf, std::as_bytes(std::span{"abcd"}).first(4))==4 && LSeekNativeFile(pf, -2, NATIVESEEKORIGIN::end)==2);
        memset(bytes,0xa5,sizeof(bytes));
        CHECK(CbReadNativeFile(pf, std::as_writable_bytes(std::span{bytes}).subspan(1, 4))==2 && bytes[0]==0xa5 && bytes[1]=='c' && bytes[2]=='d' && bytes[3]==0xa5 && bytes[5]==0xa5);
        CHECK(CbReadNativeFile(pf, std::as_writable_bytes(std::span{bytes}).subspan(3, 1))==0 && bytes[3]==0xa5);
        CHECK(FNativeStreamEof(pf) && LNativePosition(pf)==4 && CbNativeFile(pf)==4 && FNativeStreamEof(pf));
        CHECK(CbReadNativeFile(pf, std::as_writable_bytes(std::span{bytes}).first(static_cast<std::size_t>(0)))==0 && FNativeStreamEof(pf));
        CHECK(LSeekNativeFile(pf, -1, NATIVESEEKORIGIN::current)==3 && !FNativeStreamEof(pf));
        errno=0;CHECK(LSeekNativeFile(pf, 0, static_cast<NATIVESEEKORIGIN>(3))==-1 && errno==EINVAL && LNativePosition(pf)==3);
        CHECK(LSeekNativeFile(pf, 0, NATIVESEEKORIGIN::begin)==0 && CbWriteNativeFile(pf, std::as_bytes(std::span{bytes}).first(static_cast<std::size_t>(0)))==0 && CbNativeFile(pf)==4);
        CHECK(ICloseNativeFile(pftemp.release())==0);
        errno=0;CHECK(!CbReadNativeFile(nullptr, std::as_writable_bytes(std::span{bytes}).first(static_cast<std::size_t>(0))) && errno==EBADF);
    }
    // Incomplete elements still expose their transferred prefix, but are not
    // counted as complete objects; neither byte position nor EOF is rolled back.
    {
        std::uint32_t word = 0xa5a5a5a5U;
        const std::uint32_t words[] = {0x01020304U, 0xf0e0d0c0U};
        pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf);
        CHECK(CWriteNative(std::span{"abc"}.first(3), pf)==3 && LSeekNativeFile(pf,0,NATIVESEEKORIGIN::begin) >= 0);
        CHECK(CReadNative(std::span{&word, 1}, pf)==0 && !memcmp(&word,"abc",3));
        CHECK(reinterpret_cast<const unsigned char *>(&word)[3]==0xa5 && LNativePosition(pf)==3 && FNativeStreamEof(pf));
        CHECK(ICloseNativeFile(pftemp.release())==0);
        pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf);
        CHECK(CWriteNative(std::span{words}, pf)==2 && LNativePosition(pf)==sizeof(words));
        CHECK(ICloseNativeFile(pftemp.release())==0);
    }
    // Stream formatting writes binary bytes and measures long output before
    // allocating its second-pass buffer; counts include bytes after a NUL.
    {
        const std::string payload(3072, 'x');
        char expected[4096], actual[4096];
        int count = -1;
        const int cb = snprintf(expected, sizeof(expected), "%ld|%llu|%c%s:end", -123L, 18446744073709551615ULL, 0, payload.c_str());
        pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf);
        CHECK(CchNativePrintf(pf,"%ld|%llu|%c%s:end%n",std::int32_t{-123},18446744073709551615ULL,0,payload,&count)==cb && count==cb);
        CHECK(LNativePosition(pf)==cb && LSeekNativeFile(pf, 0, NATIVESEEKORIGIN::begin) >= 0);
        CHECK(CReadNative(std::span{actual}, pf)==static_cast<std::size_t>(cb) && !memcmp(actual,expected,cb));
        CHECK(ICloseNativeFile(pftemp.release())==0);
        pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf);
        count=-1;
        CHECK(CchNativePrintf(pf,"ab%n%c",&count,0)==3 && count==2 && CbNativeFile(pf)==3);
        errno=0;CHECK(CchNativePrintf(pf,"prefix %d")==-1 && errno==EINVAL && CbNativeFile(pf)==3);
        errno=0;CHECK(CchNativePrintf(pf,nullptr)==-1 && errno==EINVAL && CbNativeFile(pf)==3);
        CHECK(ICloseNativeFile(pftemp.release())==0);
    }
    // Metadata scanning commits each field and leaves the first non-digit unread.
    pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf && IPutNativeString(" \t-2147483648\n+9223372036854775807!",pf)==0 && LSeekNativeFile(pf, 0, NATIVESEEKORIGIN::begin) >= 0);
    CHECK(CNativeScan(pf,"%d\n%lld",&player,&played)==2 && player==std::numeric_limits<std::int32_t>::min() && played==std::numeric_limits<std::int64_t>::max());
    CHECK(ChGetNativeFile(pf)=='!' && ICloseNativeFile(pftemp.release())==0);
    pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf && IPutNativeString("7 2147483648;",pf)==0 && LSeekNativeFile(pf, 0, NATIVESEEKORIGIN::begin) >= 0);
    version=123;player=456;
    CHECK(CNativeScan(pf,"%d %d",&version,&player)==1 && version==7 && player==456 && ChGetNativeFile(pf)==';');
    CHECK(ICloseNativeFile(pftemp.release())==0);
    pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf && IPutNativeString("7 +!",pf)==0 && LSeekNativeFile(pf, 0, NATIVESEEKORIGIN::begin) >= 0);
    player=456;
    CHECK(CNativeScan(pf,"%d %d",&version,&player)==1 && player==456 && ChGetNativeFile(pf)=='!');
    CHECK(ICloseNativeFile(pftemp.release())==0);
    pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf && IPutNativeString("-9223372036854775808 9223372036854775808?",pf)==0 && LSeekNativeFile(pf, 0, NATIVESEEKORIGIN::begin) >= 0);
    CHECK(CNativeScan(pf,"%lld",&played)==1 && played==std::numeric_limits<std::int64_t>::min());
    errno=0;CHECK(CNativeScan(pf,"%lld",&played)==0 && played==std::numeric_limits<std::int64_t>::min() && errno==ERANGE && ChGetNativeFile(pf)=='?');
    CHECK(ICloseNativeFile(pftemp.release())==0);
    pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf && CNativeScan(pf,"%d",&version)==EOF && ICloseNativeFile(pftemp.release())==0);
    pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf && IPutNativeString("7",pf)==0 && LSeekNativeFile(pf, 0, NATIVESEEKORIGIN::begin) >= 0);
    CHECK(CNativeScan(pf,"%d %d",&version,&player)==1 && version==7 && player==456 && FNativeStreamEof(pf));
    CHECK(LSeekNativeFile(pf, 0, NATIVESEEKORIGIN::begin) >= 0);
    errno=0;CHECK(CNativeScan(pf,"%lld",&player)==0 && errno==EINVAL && LNativePosition(pf)==0);
    errno=0;CHECK(CNativeScan(pf,"%d")==0 && errno==EINVAL && LNativePosition(pf)==0);
    errno=0;CHECK(CNativeScan(pf,"%d",static_cast<int *>(nullptr))==0 && errno==EINVAL && LNativePosition(pf)==0);
    CHECK(ICloseNativeFile(pftemp.release())==0);
    pftemp=NfoNativeTemporary();pf=pftemp.get();CHECK(pf && IPutNativeString("8",pf)==0 && LSeekNativeFile(pf,0,NATIVESEEKORIGIN::begin) >= 0);
    const char szScanFormat[] = {'%', 'd'};
    CHECK(CNativeScan(pf,std::string_view{szScanFormat,sizeof(szScanFormat)},&version)==1 && version==8 && ICloseNativeFile(pftemp.release())==0);
    puts("File service binary, read/write transition, EOF/seek, exclusive creation, live sizes, truncate/extend, identity and metadata tests passed");
    return 0;
}
