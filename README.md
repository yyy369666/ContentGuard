# ContentGuard

[![CI](https://github.com/yyy369666/ContentGuard/actions/workflows/ci.yml/badge.svg)](https://github.com/yyy369666/ContentGuard/actions/workflows/ci.yml)

C++17 本地文本审核服务。使用 Aho–Corasick 自动机识别关键词，用 SQLite 追加记录每次操作。配套 Java 项目 AuditTest 通过 HTTP 测试同一服务。适合学习审核状态流转、并发冲突与规则回归。

## 快速运行

需要 CMake 3.20+、C/C++17 编译器和网络。首次配置下载固定版本的 cpp-httplib、nlohmann/json 和 SQLite，并验证 SHA-256。Windows MinGW 请在首条命令后加 -G "MinGW Makefiles"。

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 2
ctest --test-dir build --output-on-failure
./build/bench
./build/guard demo.db
```

数据库文件默认为 guard.db。运行临时测试可改用 ./build/guard :memory: 。另开一个终端，使用 UTF-8 文本请求。

```bash
url=http://127.0.0.1:18781
curl -d '高额返利' "$url/scan/v2"
curl -d '加群' "$url/notes/post1/0/submit"
curl -d '广告' "$url/notes/post1/1/reject"
curl -d '请核实上下文' "$url/notes/post1/2/appeal"
curl -d '核实通过' "$url/notes/post1/3/approve"
curl "$url/notes/post1/history"
```

## 设计取舍

1. POST /scan/v1 和 /scan/v2 只读。匹配器按 UTF-8 字节建 Trie，广度优先构建失败指针并继承后缀输出。“高额返利”会同时返回“高额返利”和“返利”，偏移分别为 0 和 6。未做文本归一化。
2. POST /notes/{id}/{revision}/{action} 以 0 创建，之后每次成功操作递增版本。submit 支持编辑，命中 v2 规则进入 pending，否则 approved。只有 pending 可 approve 或 reject，只有 rejected 可提交非空 appeal。重放旧请求返回 409。
3. 每次变更追加完整快照。进程内互斥锁串行化读写，联合主键 (id,rev) 防止同一版本重复落库。GET /notes/{id}/history 按版本返回历史。单连接、全局锁与无分页历史限制吞吐量，适合本地演示。
4. 仅监听回环地址，载荷上限 8192 字节。无身份认证，记录明文，请只用合成数据。规则命中仅表示需要复审。

## 验证和复现

checks.cpp 固定随机种子，生成 1,000 组含重复、后缀及中文匹配的字符串，以逐词查找校验每个命中位置和总数。

bench.cpp 生成 500 个固定前缀词与 2,000 篇 512 字节合成文本。Windows、MinGW g++ 16.2、-O2，连续五轮，单位毫秒。复测可运行 g++ -O2 -std=c++17 bench.cpp -o bench。两种算法每轮均命中 1,000 次。

|过程|第1轮|第2轮|第3轮|第4轮|第5轮|中位数|
|---|---:|---:|---:|---:|---:|---:|
|构建自动机|0.1271|0.1243|0.1296|0.1256|0.1316|0.1271|
|逐词 find|105.939|107.183|122.935|131.818|128.332|122.935|
|自动机扫描|3.7575|3.7914|4.0932|4.3532|3.6813|3.7914|

计时只覆盖内存匹配，构建单列。词表分布、文本长度与硬件会影响结果，不能外推到接口时延。

## 持续集成

推送代码、提交拉取请求或手动触发时运行测试。查看 [GitHub Actions 运行记录](https://github.com/yyy369666/ContentGuard/actions/workflows/ci.yml) 或 [工作流配置](.github/workflows/ci.yml)。
