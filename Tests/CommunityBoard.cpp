#include "../Source/TiltShade/CommunityBoard.h"
#include <cassert>
#include <iostream>

using namespace Shade;
static CompetitionReceipt weekly(std::string alias,int score=100,int stages=5,int hp=900,std::uint32_t ms=75000,std::int64_t period=3000) {
    return {CompetitionKind::Weekly,period,std::move(alias),score,stages,hp,ms,true};
}
int main(){
    CompetitionReceipt entry=weekly("Marble-12345678",9876);
    const auto code=entry.code();
    std::cout << code << '\n';
    CompetitionReceipt loaded;
    assert(CompetitionReceipt::decode(code,loaded));
    assert(loaded.code()==code);
    auto bad=code;bad.back()=bad.back()=='1'?'2':'1';
    assert(!CompetitionReceipt::decode(bad,loaded) && loaded.code()==code);
    assert(!CompetitionReceipt::decode(code+"\n",loaded));
    entry.gearFree=false;assert(entry.code().empty());
    assert(!weekly("Bad Name").valid());
    assert(!weekly("x",0,5,0).valid());
    assert(weekly("x",0,4,0).valid());
    assert(!weekly("x",0,6).valid());
    assert(!weekly("x",0,5,1001).valid());
    assert(!weekly("x",0,5,1000,0).valid());
    assert(!weekly("x",0,5,1000,1,-1).valid());
    assert(CommunityBoard::currentPeriod(CompetitionKind::Weekly,345599)==0);
    assert(CommunityBoard::currentPeriod(CompetitionKind::Weekly,345600)==1);
    assert(CommunityBoard::currentPeriod(CompetitionKind::Daily,86400)==1);
    assert(CommunityBoard::currentPeriod(CompetitionKind::Daily,-1)==-1);
    CommunityBoard board; assert(board.setAlias(makeCompetitionAlias(1234)));
    assert(board.importCode(code));
    assert(board.add(weekly("MARBLE-12345678",9000))); // same alias, lower score
    assert(board.add(weekly("Another",9999,4))); // stage progress ranks first
    assert(board.add(weekly("Faster",9876,5,900,70000)));
    assert(board.add(weekly("Perfect",9876,5,1000,90000)));
    const auto rows=board.rankings(CompetitionKind::Weekly,3000);
    assert(rows.size()==4 && rows[0].alias=="Perfect" && rows[1].alias=="Faster" &&
        rows[2].alias=="Marble-12345678" && rows[3].alias=="Another");
    assert(board.add(weekly("faster",10000)));
    assert(board.rankings(CompetitionKind::Weekly,3000)[0].alias=="faster");
    assert(board.add(weekly("OtherDate",4000,5,900,75000,3001)));
    assert(board.rankings(CompetitionKind::Weekly,3001).size()==1);
    assert(board.rankings(CompetitionKind::Daily,3000).empty());
    CommunityBoard second;
    assert(second.decode(board.encode()));
    assert(second.encode()==board.encode());
    auto damaged=board.encode();damaged[5]='!';
    assert(!second.decode(damaged) && second.encode()==board.encode());
    CommunityBoard empty;empty.alias="Marble";assert(second.decode(empty.encode()));assert(second.entries.empty());
    for(int i=0;i<100;++i) assert(board.add(weekly("A"+std::to_string(i),i)));
    assert(board.rankings(CompetitionKind::Weekly,3000).size()==CommunityBoard::MaxPerCompetition);
    assert(board.rankings(CompetitionKind::Weekly,3000)[0].alias=="faster");
    assert(second.decode(board.encode()));
    // Bounded archive can't be exhausted by arbitrarily old imports.
    for(int i=10;i<400;++i) assert(board.add(weekly("Guest",1,5,900,2000,3001+i)));
    assert(board.entries.size()<=CommunityBoard::MaxEntries);
    const std::string before=board.encode();
    assert(board.add(weekly("Aging",99,5,900,2000,1)));
    assert(before==board.encode());
    assert(second.decode(board.encode()) && second.entries.size()==board.entries.size());
    std::cout << "Competition receipt validation, bounded board, local save and duplicate handling passed\n";
}
