#include "src/movie.h"
#include <fstream>
#include <sstream>
#include <iostream>

int main() {
    for(auto header:{"2ED822F2","44EAB4AB","7D237B80","PPT2-SOLO-V1:80000000","PPT2-SOLO-V1:"}) {
        istringstream bad(string(header)+"\n_\n");
        try { parse(bad); }
        catch(const runtime_error&) { continue; }
        throw runtime_error("Invalid movie accepted");
    }
    ifstream sample("examples/ops_test.tas");
    auto movie=parse(sample);
    require(movie.seed==0x08dbc194 && movie.frames.at(5)==1,"Unexpected example");
    auto state=movie.seed;
    auto pair=generateSolo(state);
    require(state==918646346,"Incorrect initial player state");
    // Six observed bags, indexed in SZJLTOI order.
    string expected="051624353602144605321016452334065212014356";
    for(int i=0;i<=4;i++) {
        if(i) slide(pair,state);
        for(int j=0;j<14;j++)
            require(pair[j]==uint32_t(expected[7*i+j]-'0'),"Recorded bag mismatch");
    }
    require(state==1267485078,"Incorrect refill state");
    cout<<"Solo replay checks passed\n";
}
