#include "matcher.hpp"
#include <random>
#include <iostream>
int main(){
    Matcher m({"a","aa","aaa","ba","aba","福利","利"});
    std::mt19937 rng(42);
    for(int i=0;i<1000;++i){
        std::string s;
        for(int j=0;j<40;++j) s+="aab"[rng()%3];
        s+="福利福利";
        auto hits=m.scan(s);
        size_t count=0;
        for(int id=0;id<(int)m.words.size();++id){
            auto& w=m.words[id];
            for(size_t p=s.find(w);p!=std::string::npos;p=s.find(w,p+1)){
                ++count;
                bool found=false;
                for(auto h:hits) if(h.rule==id && h.start==p) found=true;
                if(!found) return 1;
            }
        }
        if(count!=hits.size()) return 2;
    }
    std::cout<<"1000 differential cases passed\n";
}
