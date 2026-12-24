#pragma once
#include "Maze.h"
#include <array>
#include <cstdint>
#include <limits>
#include <string>

namespace Shade {
// A deliberately bounded 12 x 6 editor. All walls are canonical internal
// cell edges; pads occupy cell centers. The code format never deserializes
// raw pointers, arbitrary dimensions, floating-point coordinates, or assets.
struct LevelCreator {
    static constexpr int Columns=12, Rows=6, Cells=Columns*Rows;
    static constexpr int VerticalEdges=(Columns-1)*Rows;
    static constexpr int Edges=VerticalEdges+Columns*(Rows-1);
    static constexpr int MaxWalls=64;
    static constexpr int WallBytes=(Edges+7)/8;
    using Walls=std::array<bool,Edges>;
    // format byte, wall bitmap, required/count/headings, pads, inventory, checksum
    static constexpr int BodySize=1+WallBytes+4+MaxFoundations+MaxTowerTypes;
    static constexpr int CodeSize=BodySize+4;
    using Code=std::array<std::uint8_t,CodeSize>;
    Level board{};
    int templateStage=0; // preserved independently from custom-game difficulty
    bool certified=false;
    // This is the layout actually tested, not merely the most recent draft.
    Code testedLayout{}, testingLayout{};
    bool testing=false;

    LevelCreator() { reset(0); }

    static Point center(int cell) {
        return {float((cell%Columns)*100+50),float((cell/Columns)*100+50)};
    }
    static int cellAt(Point at) {
        if(!std::isfinite(at.x) || !std::isfinite(at.y) || at.x<0 || at.y<0 ||
            at.x>=WorldWidth || at.y>=WorldHeight) return -1;
        return int(at.y/100)*Columns+int(at.x/100);
    }
    static int exactCell(Point at) {
        int n=cellAt(at);
        return n>=0 && (at-center(n)).length()<.01f?n:-1;
    }
    static Box edgeBox(int e) {
        if(e<0 || e>=Edges) return {};
        if(e<VerticalEdges) {
            int col=e%(Columns-1)+1,row=e/(Columns-1);
            return {float(col*100-8),float(row*100),16,100};
        }
        const int index=e-VerticalEdges;
        const int col=index%Columns,row=index/Columns+1;
        return {float(col*100),float(row*100-8),100,16};
    }
    static int edgeBetween(int a,int b) {
        if(a<0 || a>=Cells || b<0 || b>=Cells) return -1;
        const int ac=a%Columns,ar=a/Columns,bc=b%Columns,br=b/Columns;
        if(ar==br && std::abs(ac-bc)==1) return ar*(Columns-1)+std::max(ac,bc)-1;
        if(ac==bc && std::abs(ar-br)==1) return VerticalEdges+(std::max(ar,br)-1)*Columns+ac;
        return -1;
    }
    static int wallIndex(Box wall) {
        if(!std::isfinite(wall.x) || !std::isfinite(wall.y) ||
           !std::isfinite(wall.w) || !std::isfinite(wall.h)) return -1;
        for(int e=0;e<Edges;e++) {
            const Box expected=edgeBox(e);
            if(wall.x==expected.x && wall.y==expected.y && wall.w==expected.w && wall.h==expected.h) return e;
        }
        return -1;
    }
    static bool readWalls(const Level& level,Walls& out) {
        out={};
        bool terminated=false;
        for(const Box wall:level.walls) {
            if(wall.w==0 && wall.h==0 && wall.x==0 && wall.y==0){ terminated=true; continue; }
            const int e=wallIndex(wall);
            if(terminated || e<0 || out[e]) return false;
            out[e]=true;
        }
        return true;
    }
    static bool writeWalls(Level& level,const Walls& walls) {
        if(std::count(walls.begin(),walls.end(),true)>MaxWalls) return false;
        int n=0;
        for(int e=0;e<Edges;e++) if(walls[e]) level.walls[n++]=edgeBox(e);
        while(n<MaxWalls) level.walls[n++]={};
        return true;
    }
    // A centerline route avoiding EVERY foundation is a sufficient
    // geometry-only certificate that the required pads cannot trap the ball.
    // Actual tower/damage solvability must still be established by playtest.
    static int findRoute(const Level& level,Point* out,int limit=Cells,bool avoidPads=true) {
        Walls walls{};
        if(!out || limit<=0 || !readWalls(level,walls)) return 0;
        std::array<bool,Cells> blocked{};
        if(avoidPads) {
            if(level.required<2 || level.required>=MaxFoundations) return 0;
            for(int j=0;j<level.padCount();j++) {
                const int p=exactCell(level.pads[j]);
                if(p<0 || blocked[p]) return 0;
                blocked[p]=true;
            }
        }
        const int start=exactCell(Start), goal=exactCell(Goal);
        if(blocked[start] || blocked[goal]) return 0;
        std::array<int,Cells> previous{}, queue{};
        previous.fill(-1);
        int head=0,tail=0;
        queue[tail++]=start;
        previous[start]=start;
        while(head<tail && previous[goal]<0) {
            const int here=queue[head++];
            const int candidates[]={here-1,here+1,here-Columns,here+Columns};
            for(int next:candidates) {
                const int e=edgeBetween(here,next);
                if(e<0 || walls[e] || blocked[next] || previous[next]>=0) continue;
                previous[next]=here;
                queue[tail++]=next;
            }
        }
        if(previous[goal]<0) return 0;
        int n=0,at=goal;
        while(at!=start && n<Cells) { queue[n++]=at; at=previous[at]; }
        if(at!=start || n>=Cells || n+1>limit) return 0;
        queue[n++]=start;
        for(int j=0;j<n;j++) out[j]=center(queue[n-j-1]);
        return n;
    }
    int route(Point* out,int limit=Cells) const { return findRoute(board,out,limit); }
    static bool structureValid(const Level& level) {
        if(level.required<2 || level.required>=MaxFoundations ||
           level.count<=level.required || level.count>MaxTowerTypes ||
           level.sentinelHeading<0 || level.sentinelHeading>=8 ||
           level.needleHeading<0 || level.needleHeading>=24) return false;
        Walls walls{};
        if(!readWalls(level,walls)) return false;
        std::array<bool,TowerTypeCount> types{};
        for(int k=0;k<level.count;k++) {
            const int type=static_cast<int>(level.inventory[k]);
            // The number of offered slots and the catalog size differ.
            if(type<0 || type>=TowerTypeCount || types[type]) return false;
            types[type]=true;
        }
        std::array<bool,Cells> used{};
        for(int p=0;p<level.padCount();p++) {
            const int cell=exactCell(level.pads[p]);
            if(cell<0 || used[cell] || cell==exactCell(Start) || cell==exactCell(Goal)) return false;
            used[cell]=true;
        }
        return true;
    }
    static bool geometryValid(const Level& level) {
        Point points[Cells]{};
        return structureValid(level) && findRoute(level,points)>0;
    }
    bool valid() const { return geometryValid(board); }
    // Convert authored wall-adjacent foundations to the editor's regular
    // centers, preferring the original location but never blocking the
    // shortest geometric route. Allows all sixty maps as templates.
    static bool snapPads(Level& level) {
        if(level.required<2 || level.required>=MaxFoundations) return false;
        Point routePoints[Cells]{};
        const int n=findRoute(level,routePoints,Cells,false);
        if(!n) return false;
        std::array<bool,Cells> used{};
        for(int j=0;j<n;j++) used[exactCell(routePoints[j])]=true;
        for(int p=0;p<level.padCount();p++) {
            const Point desired=level.pads[p];
            int best=-1;
            float nearest=std::numeric_limits<float>::max();
            for(int i=0;i<Cells;i++) if(!used[i]) {
                const float distance=(desired-center(i)).length();
                if(distance<nearest) { nearest=distance; best=i; }
            }
            if(best<0) return false;
            level.pads[p]=center(best);
            used[best]=true;
        }
        for(int p=level.padCount();p<10;p++) level.pads[p]={};
        return true;
    }
    void invalidate() { certified=false; testing=false; testedLayout={}; testingLayout={}; }
    bool reset(int stage=0) {
        if(stage<0 || stage>=LevelCount) return false;
        Level draft=Levels[stage];
        draft.name="Community Maze";
        Walls walls{};
        if(!readWalls(draft,walls) || !writeWalls(draft,walls) ||
           !snapPads(draft) || !geometryValid(draft)) return false;
        board=draft;
        templateStage=stage;
        invalidate();
        return true;
    }
    bool clear() {
        Level draft=board;
        if(!writeWalls(draft,Walls{}) || !snapPads(draft) || !geometryValid(draft)) return false;
        board=draft;
        invalidate();
        return true;
    }
    static int nearestEdge(Point at,float tolerance=38.f) {
        if(cellAt(at)<0 || !std::isfinite(tolerance) || tolerance<0) return -1;
        int best=-1;
        float distance=tolerance+.001f;
        for(int e=0;e<Edges;e++) {
            const Box b=edgeBox(e);
            const bool vertical=b.h>b.w;
            Point line=vertical?Point{b.x+b.w*.5f,std::clamp(at.y,b.y,b.y+b.h)}:
                                Point{std::clamp(at.x,b.x,b.x+b.w),b.y+b.h*.5f};
            const float d=(at-line).length();
            if(d<distance){ distance=d; best=e; }
        }
        return best;
    }
    bool toggleEdge(int e) {
        if(e<0 || e>=Edges) return false;
        Walls walls{};
        if(!readWalls(board,walls)) return false;
        walls[e]=!walls[e];
        if(!writeWalls(board,walls)) return false;
        invalidate();  // invalid draft may be edited, never published
        return true;
    }
    bool toggleWall(Point at) { return toggleEdge(nearestEdge(at)); }
    bool movePad(int p,Point at) {
        if(p<0 || p>=board.padCount()) return false;
        const int cell=cellAt(at);
        if(cell<0 || cell==exactCell(Start) || cell==exactCell(Goal)) return false;
        for(int j=0;j<board.padCount();j++) if(j!=p && exactCell(board.pads[j])==cell) return false;
        if(exactCell(board.pads[p])==cell) return true;
        board.pads[p]=center(cell);
        invalidate();
        return true;
    }
    bool cycleTower(int slot) {
        if(slot<0 || slot>=board.count) return false;
        const int current=static_cast<int>(board.inventory[slot]);
        if(current<0 || current>=TowerTypeCount) return false;
        for(int j=1;j<TowerTypeCount;j++) {
            const auto next=static_cast<Tower>((current+j)%TowerTypeCount);
            bool occupied=false;
            for(int i=0;i<board.count;i++) occupied|=(i!=slot && board.inventory[i]==next);
            if(!occupied) {
                board.inventory[slot]=next;
                invalidate();
                return true;
            }
        }
        return false;
    }
    bool cycleRequired() {
        if(board.required<2 || board.required>=MaxFoundations) return false;
        Level draft=board;
        draft.required=draft.required==MaxFoundations-1?2:draft.required+1;
        const int target=std::min(draft.required+2,MaxTowerTypes);
        if(target>draft.count) {
            for(int type=0;type<TowerTypeCount && draft.count<target;type++) {
                auto value=static_cast<Tower>(type);
                bool found=false;
                for(int k=0;k<draft.count;k++) found|=draft.inventory[k]==value;
                if(!found) draft.inventory[draft.count++]=value;
            }
        } else draft.count=target;
        if(!snapPads(draft) || !geometryValid(draft)) return false;
        board=draft;
        invalidate();
        return true;
    }
    bool rotateSentinel() { board.sentinelHeading=(board.sentinelHeading+1)%8; invalidate(); return true; }
    bool rotateNeedle() { board.needleHeading=(board.needleHeading+1)%24; invalidate(); return true; }

    static std::uint32_t checksum(const std::uint8_t* bytes,int count) {
        std::uint32_t value=2166136261u;
        for(int i=0;i<count;i++) value=(value^bytes[i])*16777619u;
        return value;
    }
    static bool encode(const Level& level,Code& bytes,bool requireRoute=true) {
        if(!(requireRoute?geometryValid(level):structureValid(level))) return false;
        Walls walls{};
        if(!readWalls(level,walls)) return false;
        bytes={};
        bytes[0]=1;
        for(int e=0;e<Edges;e++) if(walls[e]) bytes[1+e/8]|=std::uint8_t(1u<<(e%8));
        int cursor=1+WallBytes;
        bytes[cursor++]=std::uint8_t(level.required);
        bytes[cursor++]=std::uint8_t(level.count);
        bytes[cursor++]=std::uint8_t(level.sentinelHeading);
        bytes[cursor++]=std::uint8_t(level.needleHeading);
        for(int p=0;p<MaxFoundations;p++) bytes[cursor++]=p<level.padCount()?std::uint8_t(exactCell(level.pads[p])):255;
        for(int k=0;k<MaxTowerTypes;k++) bytes[cursor++]=k<level.count?std::uint8_t(level.inventory[k]):255;
        if(cursor!=BodySize) return false;
        const auto crc=checksum(bytes.data(),BodySize);
        for(int i=0;i<4;i++) bytes[cursor++]=std::uint8_t(crc>>(8*i));
        return true;
    }
    static bool decode(const Code& bytes,Level& out,bool requireRoute=true) {
        if(bytes[0]!=1) return false;
        std::uint32_t crc=0;
        for(int i=0;i<4;i++) crc|=std::uint32_t(bytes[BodySize+i])<<(8*i);
        if(crc!=checksum(bytes.data(),BodySize)) return false;
        // Unused bitmap bits must be zero for one unambiguous representation.
        for(int e=Edges;e<WallBytes*8;e++) if(bytes[1+e/8]&(1u<<(e%8))) return false;
        Level candidate{};
        candidate.name="Community Maze";
        Walls walls{};
        for(int e=0;e<Edges;e++) walls[e]=(bytes[1+e/8]&(1u<<(e%8)))!=0;
        if(!writeWalls(candidate,walls)) return false;
        int cursor=1+WallBytes;
        candidate.required=bytes[cursor++];
        candidate.count=bytes[cursor++];
        candidate.sentinelHeading=bytes[cursor++];
        candidate.needleHeading=bytes[cursor++];
        if(candidate.required<2 || candidate.required>=MaxFoundations ||
           candidate.count<=candidate.required || candidate.count>MaxTowerTypes) return false;
        for(int p=0;p<MaxFoundations;p++) {
            const int n=bytes[cursor++];
            if(p<candidate.padCount()) {
                if(n>=Cells) return false;
                candidate.pads[p]=center(n);
            } else if(n!=255) return false;
        }
        for(int k=0;k<MaxTowerTypes;k++) {
            const int type=bytes[cursor++];
            if(k<candidate.count) {
                if(type>=TowerTypeCount) return false;
                candidate.inventory[k]=static_cast<Tower>(type);
            } else if(type!=255) return false;
        }
        if(cursor!=BodySize || !(requireRoute?geometryValid(candidate):structureValid(candidate))) return false;
        out=candidate;
        return true;
    }
    static const char* alphabet() { return "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"; }
    static std::string textCode(const Code& bytes) {
        std::string code="TSL1-";
        std::uint32_t buffer=0;
        int bits=0;
        for(std::uint8_t value:bytes) {
            buffer=(buffer<<8)|value; bits+=8;
            while(bits>=6){ bits-=6; code.push_back(alphabet()[(buffer>>bits)&63u]); }
        }
        if(bits) code.push_back(alphabet()[(buffer<<(6-bits))&63u]);
        return code;
    }
    static bool parseText(const std::string& input,Code& code) {
        constexpr std::size_t size=5+(CodeSize*8+5)/6;
        if(input.size()!=size || input.compare(0,5,"TSL1-")!=0) return false;
        Code bytes{};
        std::uint32_t buffer=0;
        int bits=0,n=0;
        for(std::size_t j=5;j<input.size();j++) {
            int value=-1;
            for(int i=0;i<64;i++) if(input[j]==alphabet()[i]){ value=i; break; }
            if(value<0) return false;
            buffer=(buffer<<6)|std::uint32_t(value); bits+=6;
            if(bits>=8) {
                bits-=8;
                if(n>=CodeSize) return false;
                bytes[n++]=std::uint8_t(buffer>>bits);
            }
        }
        if(n!=CodeSize || (bits && (buffer&((1u<<bits)-1u)))) return false;
        code=bytes;
        return true;
    }
    bool beginPlaytest(Maze& game) {
        Code code{};
        if(!encode(board,code)) return false;
        game=Maze{};
        game.customBoard=&board;
        game.allowOptionalGear=false;
        game.reset(false);
        testingLayout=code;
        testing=true;
        return true;
    }
    bool finishPlaytest(const Maze& game) {
        Code code{};
        // Test in the real run engine. Gear, imported claims, stale layout
        // revisions and ordinary campaign wins do not certify a draft.
        if(!testing || game.customBoard!=&board || game.phase!=Phase::Won ||
           game.ramp>=0 || game.pipe>=0 || game.usedRamp || game.usedPipe ||
           game.advanced || game.usedRebound || game.usedBlackout ||
           game.health<=0 || !std::isfinite(game.health) || !std::isfinite(game.time) || game.time<=0 ||
           !std::isfinite(game.ball.x) || !std::isfinite(game.ball.y) || (game.ball-Goal).length()>=26 || !game.ready() || !encode(board,code) || code!=testingLayout) return false;
        certified=true;
        testedLayout=code;
        testing=false;
        return true;
    }
    std::string shareCode() const {
        Code code{};
        return certified && encode(board,code) && code==testedLayout?textCode(code):std::string{};
    }
    // A local save can hold an unfinished disconnected draft. Its format
    // is deliberately different from the public code; importCode never
    // accepts it. Certification here is merely local persistence of a
    // previously tested layout, not a remotely authenticated proof.
    static std::string draftChecksum(const std::string& payload) {
        const auto value=checksum(reinterpret_cast<const std::uint8_t*>(payload.data()),
                                  static_cast<int>(payload.size()));
        static constexpr char digits[]="0123456789abcdef";
        std::string result;
        for(int i=7;i>=0;i--) result.push_back(digits[(value>>(i*4))&15u]);
        return result;
    }
    std::string draftCode() const {
        Code code{};
        if(!encode(board,code,false) || templateStage<0 || templateStage>=LevelCount) return {};
        const bool savedCertified=certified && code==testedLayout && valid();
        std::string payload="TSD1-";
        payload.push_back(savedCertified?'1':'0');
        payload.push_back(char('0'+templateStage/10));
        payload.push_back(char('0'+templateStage%10));
        payload+=textCode(code);
        return payload+draftChecksum(payload);
    }
    bool loadDraft(const std::string& input) {
        constexpr std::size_t boardTextSize=5+(CodeSize*8+5)/6;
        constexpr std::size_t payloadSize=8+boardTextSize;
        if(input.size()!=payloadSize+8 || input.compare(0,5,"TSD1-")!=0 ||
           (input[5]!='0' && input[5]!='1') ||
           input[6]<'0' || input[6]>'9' || input[7]<'0' || input[7]>'9' ||
           input.substr(payloadSize)!=draftChecksum(input.substr(0,payloadSize))) return false;
        const int stage=(input[6]-'0')*10+input[7]-'0';
        if(stage<0 || stage>=LevelCount) return false;
        Code code{};
        Level draft{};
        const bool savedCertified=input[5]=='1';
        if(!parseText(input.substr(8,boardTextSize),code) || !decode(code,draft,false) ||
           (savedCertified && !geometryValid(draft))) return false;
        board=draft;
        templateStage=stage;
        invalidate();
        if(savedCertified) { certified=true; testedLayout=code; }
        return true;
    }
    bool importCode(const std::string& input) {
        Code code{};
        Level draft{};
        if(!parseText(input,code) || !decode(code,draft)) return false;
        board=draft;
        // A checksum is corruption detection, not proof of an honest clear.
        // Replay the imported board to certify it before re-export.
        invalidate();
        return true;
    }
};
}
