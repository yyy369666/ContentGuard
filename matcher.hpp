#pragma once
#include <string>
#include <vector>
#include <queue>
#include <unordered_map>

struct Hit { int rule; size_t start; };
class Matcher {
    struct Node {
        std::unordered_map<char,int> next;
        int fail = 0;
        std::vector<int> output;
    };
    std::vector<Node> nodes{1};
    int advance(int state, char c) const {
        while (state && !nodes[state].next.count(c)) state = nodes[state].fail;
        auto it = nodes[state].next.find(c);
        return it == nodes[state].next.end() ? 0 : it->second;
    }
public:
    const std::vector<std::string> words;
    explicit Matcher(std::vector<std::string> rules): words(std::move(rules)) {
        for (int id=0; id<(int)words.size(); ++id) {
            int n=0;
            for (char c: words[id]) {
                if (!nodes[n].next.count(c)) {
                    nodes[n].next[c]=int(nodes.size());
                    nodes.emplace_back();
                }
                n=nodes[n].next.at(c);
            }
            nodes[n].output.push_back(id);
        }
        std::queue<int> q;
        for (auto edge:nodes[0].next) q.push(edge.second);
        while (!q.empty()) {
            int n=q.front(); q.pop();
            for (auto [c,k]:nodes[n].next) {
                int f=advance(nodes[n].fail,c);
                nodes[k].fail=f;
                auto& dst=nodes[k].output;
                dst.insert(dst.end(),nodes[f].output.begin(),nodes[f].output.end());
                q.push(k);
            }
        }
    }
    std::vector<Hit> scan(const std::string& text) const {
        std::vector<Hit> hits;
        int n=0;
        for (size_t i=0;i<text.size();++i) {
            n=advance(n,text[i]);
            for(int id:nodes[n].output) hits.push_back({id,i+1-words[id].size()});
        }
        return hits;
    }
};
