#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cctype>
#include <string_view>
#include <cstdint>
#include <istream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;
using BagPair = array<uint32_t,14>;
struct Movie { uint32_t seed{}; vector<uint8_t> frames; };

inline void require(bool ok, string message) {
    if (!ok) throw runtime_error(message);
}

inline uint64_t draw(uint32_t& state) {
    uint64_t value=uint64_t(state)*0x5851F42D4C957F2DULL+1;
    state=(value>>32)&0x7fffffff;
    return value;
}

inline void bag(uint32_t& seed,uint32_t* out) {
    for(int i=0;i<7;++i) out[i]=i;
    for(int i=0;i<7;++i) {
        uint64_t t=draw(seed);
        swap(out[i],out[i+t%(7-i)]);
    }
}

inline BagPair generateSolo(uint32_t& seed) {
    require(seed<0x80000000u,"Invalid solo replay seed");
    // The color buffer consumes five draws and three shuffles of 656 draws.
    for(int i=0;i<1973;++i) draw(seed);
    BagPair out{};
    bag(seed,out.data());
    bag(seed,out.data()+7);
    // Only the first two of nine bags survive. One more draw seeds Think.
    for(int i=0;i<7*7+1;++i) draw(seed);
    return out;
}
inline void slide(BagPair& pair,uint32_t& seed){
    copy_n(pair.begin()+7,7,pair.begin());
    bag(seed,pair.data()+7);
}

inline string names(const BagPair& pair) {
    string result;
    for(auto id:pair) result+="SZJLTOI"[id];
    return result;
}

inline uint32_t number(string_view s,int base) {
    uint32_t n{};
    auto [p,err]=from_chars(s.data(),s.data()+s.size(),n,base);
    require(err==errc{} && p==s.data()+s.size(),"Invalid number: "+string(s));
    return n;
}

inline Movie parse(istream& in) {
    Movie m;
    string line;
    for(unsigned row=1;getline(in,line);row++) {
        if(row==1 && line.starts_with("\xef\xbb\xbf")) line.erase(0,3);
        if(auto comment=line.find_first_of("#;");comment!=string::npos) line.erase(comment);
        line.erase(remove_if(line.begin(),line.end(),[](unsigned char c){return isspace(c);}),line.end());
        if(row==1) {
            require(line.starts_with("PPT2-SOLO-V1:"),"Expected PPT2-SOLO-V1: followed by a replay seed. Old movies are incompatible.");
            line.erase(0,string_view("PPT2-SOLO-V1:").size());
            m.seed=number(line,16);
            require(m.seed<0x80000000u,"PPT2 needs a 31-bit hex replay seed");
            continue;
        }
        if(line.empty()) continue;
        size_t i=0;
        uint8_t mask=0;
        for(;i<line.size() && !isdigit((unsigned char)line[i]);i++) {
            switch(toupper((unsigned char)line[i])) {
                case '_': break;
                case '<': mask|=1; break;
                case '>': mask|=2; break;
                case 'D': mask|=4; break;
                case 'V': mask|=8; break;
                case 'L': mask|=0x10; break;
                case 'R': mask|=0x20; break;
                case 'H': mask|=0x40; break;
                default: throw runtime_error("Bad input line "+to_string(row));
            }
        }
        unsigned count=i==line.size()?1:number(string_view(line).substr(i),10);
        require(i && count && count<=10803-m.frames.size(),"Invalid frame count at line "+to_string(row));
        m.frames.insert(m.frames.end(),count,mask);
    }
    require(in.eof() && !m.frames.empty(),"Missing TAS input");
    return m;
}

inline void nextFrame(uint32_t before,uint32_t after) {
    if(after!=before+1) throw runtime_error("Clock changed from "+to_string(before)+" to "+to_string(after));
}

inline bool isBag(const BagPair& a) {
    for(int b:{0,7}) {
        unsigned bits=0;
        for(int i=b;i<b+7;i++) {
            if(a[i]>6) return false;
            bits|=1u<<a[i];
        }
        if(bits!=127) return false;
    }
    return true;
}
