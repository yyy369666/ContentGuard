#include "matcher.hpp"
#include <chrono>
#include <iostream>
#include <random>
using namespace std;
using Clock=chrono::steady_clock;
int main(){
    mt19937 g(2026);
    vector<string> words,docs;
    for(int i=0;i<500;++i) words.push_back("tag"+to_string(10000+i));
    for(int i=0;i<2000;++i){
        string s(512,' ');
        for(auto& c:s) c='a'+g()%26;
        if(i%2==0) s.replace(g()%500,8,words[g()%500]);
        docs.push_back(s);
    }
    auto start=Clock::now();
    Matcher m(words);
    auto elapsed=[&](){ return chrono::duration<double,milli>(Clock::now()-start).count(); };
    cout<<"build_ms="<<elapsed()<<'\n';
    size_t naive=0,ac=0;
    start=Clock::now();
    for(auto& s:docs) for(auto& w:words)
        for(auto pos=s.find(w);pos!=string::npos;pos=s.find(w,pos+1)) ++naive;
    cout<<"find_ms="<<elapsed()<<" hits="<<naive<<'\n';
    start=Clock::now();
    for(auto& s:docs) ac+=m.scan(s).size();
    cout<<"scan_ms="<<elapsed()<<" hits="<<ac<<'\n';
    return ac!=naive || ac!=1000;
}
