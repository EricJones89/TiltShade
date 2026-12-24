#include <cassert>
#include <cstdio>
#include <random>
#include "../Source/TiltShade/LevelCreator.h"

using namespace Shade;

static void updateChecksum(LevelCreator::Code& code) {
    const auto sum=LevelCreator::checksum(code.data(),LevelCreator::BodySize);
    for(int i=0;i<4;i++) code[LevelCreator::BodySize+i]=std::uint8_t(sum>>(i*8));
}

static void setupEasy(LevelCreator& creator) {
    assert(creator.reset(0) && creator.clear());
    for(int p=0;p<creator.board.padCount();p++) {
        const Point destination=LevelCreator::center(60+p);
        assert(creator.movePad(p,destination));
    }
    assert(creator.valid());
}
static Maze runRealPlaytest(LevelCreator& creator) {
    Maze game;
    assert(creator.beginPlaytest(game) && !game.allowOptionalGear);
    assert(!game.placeAddon({250,150},true,{3,3,true}));
    // Beacon and Sentinel away from the route.
    assert(game.type(0)==Tower::Sentinel && game.type(2)==Tower::Beacon);
    assert(game.installTower(0,0));
    assert(game.installTower(2,1));
    assert(game.ready());
    game.reset(true);
    Point path[LevelCreator::Cells]{};
    const int count=creator.route(path);
    assert(count>=2);
    for(int i=0;i<count;i++) {
        for(int j=0;j<360 && game.phase==Phase::Run;j++) {
            Point d=path[i]-game.ball;
            if(d.length()<8 && game.velocity.length()<40) break;
            Point force=d*.05f-game.velocity*.013f;
            game.step(force*(1/std::max(1.f,force.length())),1.f/120);
        }
    }
    assert(game.phase==Phase::Won && game.health>0);
    return game;
}
int main() {
    LevelCreator creator;
    // Every campaign board is available as an editor template. These tests
    // prove geometry routes, not actual tower solvability of every edited map.
    for(int i=0;i<LevelCount;i++) {
        assert(creator.reset(i) && creator.valid() && creator.templateStage==i);
        assert(creator.board.padCount()==creator.board.required+1);
        assert(creator.board.count>creator.board.required);
        Point path[LevelCreator::Cells]{};
        int length=creator.route(path);
        assert(length>=14);
        assert((path[0]-Start).length()<.01f && (path[length-1]-Goal).length()<.01f);
        for(int j=1;j<length;j++) {
            assert(std::abs((path[j]-path[j-1]).length()-100.f)<.01f);
            for(const auto wall:creator.board.walls) if(wall.w) assert(!wall.contains((path[j]+path[j-1])*.5f));
            for(int k=0;k<creator.board.padCount();k++) assert((path[j]-creator.board.pads[k]).length()>70.f);
        }
        LevelCreator::Code bytes{};
        assert(LevelCreator::encode(creator.board,bytes));
        const auto text=LevelCreator::textCode(bytes);
        LevelCreator fromCode;
        assert(fromCode.importCode(text));
        LevelCreator::Code bytes2{};
        assert(LevelCreator::encode(fromCode.board,bytes2));
        assert(bytes==bytes2);
        assert(fromCode.shareCode().empty());
    }

    setupEasy(creator);
    // The seven inventory slots can select any of the ten beam behaviors.
    std::array<bool,TowerTypeCount> visited{};
    for(int i=0;i<TowerTypeCount*2;i++) {
        assert(creator.cycleTower(0));
        visited[int(creator.board.inventory[0])]=true;
        LevelCreator::Code fresh{};
        Level decoded{};
        assert(LevelCreator::encode(creator.board,fresh) && LevelCreator::decode(fresh,decoded));
        assert(decoded.inventory[0]==creator.board.inventory[0]);
    }
    for(Tower type:{Tower::Tracker,Tower::Scanner,Tower::Pulse}) assert(visited[int(type)]);
    setupEasy(creator);
    assert(creator.shareCode().empty());
    assert(!creator.movePad(-1,Start));
    assert(!creator.movePad(0,Goal));
    assert(!creator.movePad(0,creator.board.pads[1]));
    assert(!creator.toggleWall({-1,50}));
    assert(!creator.toggleWall({50,50})); // center is not a grid edge
    assert(creator.toggleWall({100,350}));
    assert(creator.toggleWall({100,350}));
    for(int i=0;i<5;i++) {
        assert(creator.cycleRequired());
        assert(creator.board.padCount()==creator.board.required+1);
        assert(creator.valid());
        assert(creator.cycleTower(0));
    }
    setupEasy(creator);
    assert(creator.rotateSentinel() && creator.rotateNeedle());
    // Closing both adjacent internal edges isolates the left-side start.
    const int start=LevelCreator::exactCell(Start);
    for(int adjacent:{start+1,start-LevelCreator::Columns,start+LevelCreator::Columns})
        assert(creator.toggleEdge(LevelCreator::edgeBetween(start,adjacent)));
    assert(!creator.valid());
    const auto disconnected=creator.draftCode();
    assert(!disconnected.empty());
    LevelCreator restoredDisconnected;
    assert(restoredDisconnected.loadDraft(disconnected));
    assert(!restoredDisconnected.valid() && restoredDisconnected.shareCode().empty());
    assert(restoredDisconnected.draftCode()==disconnected);
    assert(!restoredDisconnected.importCode(disconnected));
    Maze invalid;
    assert(!creator.beginPlaytest(invalid));
    assert(creator.shareCode().empty());

    setupEasy(creator);
    Maze game;
    assert(creator.beginPlaytest(game));
    assert(!creator.finishPlaytest(game));
    Maze unrelated;
    unrelated.phase=Phase::Won;
    assert(!creator.finishPlaytest(unrelated));
    game=runRealPlaytest(creator);
    assert(!creator.shareCode().size());
    game.usedPipe=true;
    assert(!creator.finishPlaytest(game));
    game.usedPipe=false;
    game.usedRebound=true;
    assert(!creator.finishPlaytest(game));
    game.usedRebound=false;
    assert(creator.finishPlaytest(game));
    const auto code=creator.shareCode();
    assert(code.size()==5+(LevelCreator::CodeSize*8+5)/6);
    assert(creator.certified);
    const auto localSave=creator.draftCode();
    LevelCreator restored;
    assert(restored.loadDraft(localSave) && restored.certified);
    assert(restored.shareCode()==code);
    assert(restored.templateStage==creator.templateStage);
    assert(!restored.importCode(localSave));
    std::string badSave=localSave;
    badSave[5]='0'; // certification is checksummed as well as the board
    assert(!restored.loadDraft(badSave));
    assert(restored.certified && restored.shareCode()==code);
    assert(!restored.loadDraft(code));
    // Edit invalidates previous clear; re-import validates structure but
    // intentionally does not trust an incoming proof claim.
    assert(creator.rotateNeedle());
    assert(!creator.certified && creator.shareCode().empty());
    assert(creator.importCode(code) && creator.valid());
    assert(!creator.certified && creator.shareCode().empty());
    const auto snapshot=creator.board;
    std::string damaged=code;
    damaged[10]=damaged[10]=='A'?'B':'A';
    assert(!creator.importCode(damaged));
    assert(!creator.importCode(code+"x"));
    assert(!creator.importCode(code.substr(0,code.size()-1)));
    assert(!creator.importCode("TSL1-"));
    assert(creator.board.count==snapshot.count && creator.board.needleHeading==snapshot.needleHeading);

    LevelCreator::Code raw{};
    assert(LevelCreator::parseText(code,raw));
    // Recompute checksum for malicious but structurally invalid inputs.
    auto malformed=raw;
    malformed[1+LevelCreator::WallBytes]=0;
    updateChecksum(malformed);
    assert(!creator.importCode(LevelCreator::textCode(malformed)));
    malformed=raw;
    malformed[LevelCreator::WallBytes]|=0x80; // unused bitmap bits
    updateChecksum(malformed);
    assert(!creator.importCode(LevelCreator::textCode(malformed)));
    malformed=raw;
    malformed[1+LevelCreator::WallBytes+4]=LevelCreator::Cells; // pad out of range
    updateChecksum(malformed);
    assert(!creator.importCode(LevelCreator::textCode(malformed)));
    malformed=raw;
    for(int i=1;i<=LevelCreator::WallBytes;i++) malformed[i]=0xff;
    malformed[LevelCreator::WallBytes]&=0x3f;
    updateChecksum(malformed);
    assert(!creator.importCode(LevelCreator::textCode(malformed)));
    // Checksum-valid yet isolated start, with otherwise well-formed metadata.
    malformed=raw;
    for(int adjacent:{start+1,start-LevelCreator::Columns,start+LevelCreator::Columns}) {
        const int edge=LevelCreator::edgeBetween(start,adjacent);
        malformed[1+edge/8]|=std::uint8_t(1u<<(edge%8));
    }
    updateChecksum(malformed);
    assert(!creator.importCode(LevelCreator::textCode(malformed)));

    // Bounded random input never allocates an oversized board or crashes.
    std::mt19937 rng(87461);
    for(int test=0;test<12000;test++) {
        LevelCreator::Code random{};
        for(auto& item:random) item=static_cast<std::uint8_t>(rng());
        if(test%2) { random=raw; random[rng()%random.size()]^=std::uint8_t(1u<<(rng()%8)); updateChecksum(random); }
        if(creator.importCode(LevelCreator::textCode(random))) assert(creator.valid());
        else assert(creator.valid());
        assert(creator.shareCode().empty());
    }
    printf("60 campaign templates, one actual no-gear creator playtest, bounded round-trip and parser fuzz checks passed.\n");
}
