#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace Shade {
// Peer-exchanged scores are intentionally UNVERIFIED. A checksum detects
// incomplete/corrupt copies, not cheating. Only the competition UI may issue
// scores from a completed gear-free run; recipients can verify the format.
enum class CompetitionKind { Daily, Weekly };

inline std::uint32_t receiptChecksum(const std::string& bytes) {
    std::uint32_t hash=2166136261u;
    for(unsigned char byte:bytes) hash=(hash^byte)*16777619u;
    return hash;
}
inline std::string receiptHex(std::uint32_t value) {
    static constexpr char digits[]="0123456789abcdef";
    std::string result(8,'0');
    for(int n=7;n>=0;--n) {
        result[std::size_t(n)]=digits[value&15u];
        value>>=4;
    }
    return result;
}
inline bool receiptInteger(const std::string& text,std::uint32_t& value) {
    if(text.empty() || text.size()>10 || (text.size()>1 && text[0]=='0')) return false;
    std::uint32_t parsed=0;
    for(char c:text) {
        if(c<'0' || c>'9') return false;
        const auto digit=std::uint32_t(c-'0');
        if(parsed>(std::numeric_limits<std::uint32_t>::max()-digit)/10u) return false;
        parsed=parsed*10u+digit;
    }
    value=parsed;
    return true;
}
inline bool validCompetitionAlias(const std::string& alias) {
    if(alias.empty() || alias.size()>16) return false;
    for(char c:alias) if(!((c>='A' && c<='Z') || (c>='a' && c<='z') ||
        (c>='0' && c<='9') || c=='_' || c=='-')) return false;
    return true;
}
inline std::string makeCompetitionAlias(std::uint64_t installationSeed) {
    // Pseudonymous, no device ID/name/account info required.
    const auto hash=receiptChecksum(std::to_string(installationSeed));
    return "Marble-"+receiptHex(hash);
}
struct CompetitionReceipt {
    CompetitionKind kind=CompetitionKind::Weekly;
    std::int64_t period=-1; // same UTC day/week index as deterministic challenges
    std::string alias;
    int score=0;
    int clearedStages=0;
    int healthTenths=0;
    std::uint32_t milliseconds=0;
    bool gearFree=false;
    static constexpr int MaxScore=10000000;
    static constexpr std::uint32_t MaxDayMilliseconds=86400000u;
    static constexpr std::int64_t MaxPeriod=2932896; // through year 9999
    static constexpr std::size_t MaxCode=120;
    bool valid() const {
        if(kind!=CompetitionKind::Daily && kind!=CompetitionKind::Weekly) return false;
        const bool weekly=kind==CompetitionKind::Weekly;
        return gearFree && period>=0 && period<=(weekly?(MaxPeriod+3)/7:MaxPeriod) &&
            validCompetitionAlias(alias) && score>=0 && score<=MaxScore &&
            clearedStages>0 && clearedStages<=(weekly?5:1) &&
            healthTenths>=0 && healthTenths<=1000 && milliseconds>0 &&
            milliseconds<=MaxDayMilliseconds*(weekly?5u:1u) &&
            (healthTenths>0 || (weekly && clearedStages<5));
    }
    std::string code() const {
        if(!valid()) return {};
        std::string payload="TSR1|";
        payload+=(kind==CompetitionKind::Daily?'D':'W');
        payload+="|"+std::to_string(period)+"|"+alias+"|"+std::to_string(score)+
            "|"+std::to_string(clearedStages)+"|"+std::to_string(healthTenths)+
            "|"+std::to_string(milliseconds)+"|G";
        return payload+"|"+receiptHex(receiptChecksum(payload));
    }
    static bool decode(const std::string& text,CompetitionReceipt& out) {
        if(text.empty() || text.size()>MaxCode) return false;
        std::string fields[10];
        std::size_t pos=0;
        for(int n=0;n<10;++n){
            const std::size_t end=text.find('|',pos);
            if(n==9) {
                if(end!=std::string::npos) return false;
                fields[n]=text.substr(pos);
            } else {
                if(end==std::string::npos) return false;
                fields[n]=text.substr(pos,end-pos);
                pos=end+1;
            }
        }
        if(fields[0]!="TSR1" || (fields[1]!="D" && fields[1]!="W") || fields[8]!="G" ||
            fields[9]!=receiptHex(receiptChecksum(text.substr(0,pos-1)))) return false;
        std::uint32_t dt=0,sc=0,st=0,hp=0,ms=0;
        if(!receiptInteger(fields[2],dt) || !receiptInteger(fields[4],sc) ||
            !receiptInteger(fields[5],st) || !receiptInteger(fields[6],hp) ||
            !receiptInteger(fields[7],ms) || sc>MaxScore || st>5 || hp>1000) return false;
        CompetitionReceipt candidate;
        candidate.kind=fields[1]=="D"?CompetitionKind::Daily:CompetitionKind::Weekly;
        candidate.period=dt;candidate.alias=fields[3];candidate.score=int(sc);
        candidate.clearedStages=int(st);candidate.healthTenths=int(hp);
        candidate.milliseconds=ms;candidate.gearFree=true;
        if(!candidate.valid()) return false;
        out=candidate;
        return true;
    }
};
inline std::string competitionKey(std::string alias) {
    // Same pseudonym differing only by ASCII case is the same entry.
    for(char& c:alias) if(c>='A' && c<='Z') c=char(c-'A'+'a');
    return alias;
}
inline bool betterCompetitionScore(const CompetitionReceipt& left,const CompetitionReceipt& right) {
    if(left.clearedStages!=right.clearedStages) return left.clearedStages>right.clearedStages;
    if(left.score!=right.score) return left.score>right.score;
    if(left.healthTenths!=right.healthTenths) return left.healthTenths>right.healthTenths;
    return left.milliseconds<right.milliseconds;
}
struct CommunityBoard {
    static constexpr std::size_t MaxEntries=256;
    static constexpr std::size_t MaxPerCompetition=64;
    static constexpr std::size_t MaxSave=MaxEntries*(CompetitionReceipt::MaxCode+1)+128;
    std::vector<CompetitionReceipt> entries;
    std::string alias;
    static std::int64_t currentPeriod(CompetitionKind kind,std::int64_t utcSeconds) {
        if(utcSeconds<0 || utcSeconds>253402300799LL) return -1;
        const auto days=utcSeconds/86400LL;
        return kind==CompetitionKind::Daily?days:(days+3)/7; // Monday UTC
    }
    bool setAlias(const std::string& name) {
        if(!validCompetitionAlias(name)) return false;
        alias=name;return true;
    }
    std::vector<CompetitionReceipt> rankings(CompetitionKind kind,std::int64_t period) const {
        std::vector<CompetitionReceipt> result;
        for(const auto& row:entries) if(row.kind==kind && row.period==period) result.push_back(row);
        std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){
            if(betterCompetitionScore(a,b)) return true;
            if(betterCompetitionScore(b,a)) return false;
            return competitionKey(a.alias)<competitionKey(b.alias);
        });
        return result;
    }
    // Returns true for a valid, known receipt (including a no-op duplicate);
    // bounded leaderboard retains only top entries per contest.
    bool add(const CompetitionReceipt& receipt) {
        if(!receipt.valid()) return false;
        const auto key=competitionKey(receipt.alias);
        for(auto& row:entries) if(row.kind==receipt.kind && row.period==receipt.period &&
            competitionKey(row.alias)==key) {
            if(betterCompetitionScore(receipt,row)) row=receipt;
            return true;
        }
        const auto rows=rankings(receipt.kind,receipt.period);
        if(rows.size()>=MaxPerCompetition) {
            const auto& worst=rows.back();
            if(!betterCompetitionScore(receipt,worst) &&
                (betterCompetitionScore(worst,receipt) || key>=competitionKey(worst.alias))) return true;
            const auto worstKey=competitionKey(worst.alias);
            entries.erase(std::remove_if(entries.begin(),entries.end(),[&](const auto& row){
                return row.kind==receipt.kind && row.period==receipt.period && competitionKey(row.alias)==worstKey;
            }),entries.end());
        }
        if(entries.size()>=MaxEntries) {
            // Old contests roll out first. A stale import must not evict a
            // newer period when the bounded local archive is already full.
            auto day=[](const auto& row){return row.kind==CompetitionKind::Weekly?row.period*7-3:row.period;};
            auto oldest=std::min_element(entries.begin(),entries.end(),[&](const auto& a,const auto& b){
                if(day(a)!=day(b)) return day(a)<day(b);
                // Within the same age, evict the worst score first.
                return betterCompetitionScore(b,a);
            });
            if(day(receipt)<day(*oldest)) return true;
            entries.erase(oldest);
        }
        entries.push_back(receipt);
        return true;
    }
    bool importCode(const std::string& code) {
        CompetitionReceipt receipt;
        return CompetitionReceipt::decode(code,receipt) && add(receipt);
    }
    std::string encode() const {
        if(!validCompetitionAlias(alias) || entries.size()>MaxEntries) return {};
        std::string payload="TSB1\n"+alias+"\n";
        for(const auto& row:entries) {
            const auto code=row.code();if(code.empty()) return {};
            payload+=code+"\n";
        }
        return payload+receiptHex(receiptChecksum(payload));
    }
    bool decode(const std::string& bytes) {
        if(bytes.size()<15 || bytes.size()>MaxSave || bytes.compare(0,5,"TSB1\n")!=0) return false;
        const auto last=bytes.rfind('\n');
        if(last==std::string::npos || bytes.size()-last!=9 ||
            bytes.substr(last+1)!=receiptHex(receiptChecksum(bytes.substr(0,last+1)))) return false;
        const auto aliasEnd=bytes.find('\n',5);
        if(aliasEnd==std::string::npos || aliasEnd>last) return false;
        CommunityBoard candidate;
        if(!candidate.setAlias(bytes.substr(5,aliasEnd-5))) return false;
        std::size_t from=aliasEnd+1, count=0;
        while(from<=last) {
            const auto end=bytes.find('\n',from);
            if(end==std::string::npos || ++count>MaxEntries || !candidate.importCode(bytes.substr(from,end-from))) return false;
            from=end+1;
        }
        if(candidate.entries.size()!=count) return false; // reject ambiguous duplicate rows
        *this=std::move(candidate);
        return true;
    }
};
} // namespace Shade
