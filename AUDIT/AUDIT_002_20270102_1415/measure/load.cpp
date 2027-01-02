// Closed-loop KWP/1 load for AUDIT_002's core-scaling cells.
//   load <port> <shape> <conns> <depth> <rows> <rels> <seconds> <warm> <cpus a,b,..>
// One thread a connection, pinned round robin. `depth` statements in flight a
// connection, each BIND+EXECUTE+CLOSE+SYNC over one named statement.
// shapes: point (uniform key), update (uniform key in the connection's stripe),
// hot (update over 64 rows), insert (issued key), setup (create and fill).
// Relation of connection c: t<c % rels>.
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <sys/socket.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <thread>
#include <vector>
using Clock = std::chrono::steady_clock;
struct W {
  std::string b;
  template <class T> W& n(T v) { b.append(reinterpret_cast<char*>(&v), sizeof v); return *this; }
  W& s(const std::string& t) { n<uint16_t>(t.size()); b += t; return *this; }
  W& text(const std::string& t) { n<uint32_t>(t.size()); b += t; return *this; }
};
static std::string Frame(uint8_t type, const std::string& p = "") {
  W w; w.n<uint32_t>(4 + p.size()).n<uint8_t>(type).n<uint8_t>(0).n<uint16_t>(0); return w.b + p;
}
static void Die(const std::string& m) { fprintf(stderr, "load: %s\n", m.c_str()); _exit(2); }
struct Conn {
  int fd; std::vector<char> buf = std::vector<char>(1 << 16); size_t head = 0, tail = 0;
  explicit Conn(int port) {
    fd = socket(AF_INET, SOCK_STREAM, 0); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    if (connect(fd, reinterpret_cast<sockaddr*>(&a), sizeof a)) Die("connect");
    int one = 1; setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
    Send(Frame(1, W().n<uint32_t>(0x3150574B).n<uint16_t>(1).n<uint16_t>(1).n<uint64_t>(0).n<uint8_t>(0).s("load").b));
    std::string e; Next(&e); Next(&e);
  }
  void Send(const std::string& s) { size_t o = 0; while (o < s.size()) { ssize_t k = send(fd, s.data() + o, s.size() - o, MSG_NOSIGNAL); if (k <= 0) Die("send"); o += k; } }
  uint8_t Next(std::string* err) {
    for (;;) {
      if (tail - head >= 8) {
        uint32_t len; memcpy(&len, &buf[head], 4);
        if (len + 4 > buf.size()) buf.resize(len + 4 + 65536);
        if (tail - head >= len + 4) {
          uint8_t t = buf[head + 4];
          if (t == 10 && err) { uint32_t ml; memcpy(&ml, &buf[head + 8 + 6], 4); err->assign(&buf[head + 8 + 10], ml); }
          head += len + 4; return t;
        }
      }
      if (head) { memmove(buf.data(), &buf[head], tail - head); tail -= head; head = 0; }
      ssize_t k = recv(fd, &buf[tail], buf.size() - tail, 0); if (k <= 0) Die("server closed"); tail += k;
    }
  }
  bool Ready(std::string* err) { bool ok = true; for (;;) { uint8_t t = Next(err); if (t == 10) ok = false; if (t == 2) return ok; } }
  void Exec(const std::string& sql) {
    Send(Frame(2, W().s("").text(sql).b) + Frame(3, W().s("p").s("").n<uint16_t>(0).b) + Frame(4, W().s("p").n<uint32_t>(0).b) + Frame(7, W().n<uint8_t>(2).s("p").b) + Frame(8));
    std::string e; if (!Ready(&e)) Die(sql.substr(0, 80) + ": " + e);
  }
};
static std::string Bound(std::vector<int64_t> ps) {
  W b; b.s("p").s("q").n<uint16_t>(ps.size());
  for (auto v : ps) b.n<uint32_t>(4).n<uint32_t>(0).n<uint32_t>(8).n<int64_t>(v);
  return Frame(3, b.b) + Frame(4, W().s("p").n<uint32_t>(0).b) + Frame(7, W().n<uint8_t>(2).s("p").b) + Frame(8);
}
int main(int c, char** v) {
  if (c < 10) Die("usage");
  int port = atoi(v[1]); std::string shape = v[2]; int conns = atoi(v[3]), depth = atoi(v[4]);
  long rows = atol(v[5]); int rels = atoi(v[6]); double secs = atof(v[7]), warm = atof(v[8]);
  std::vector<int> cpus; for (char* p = strtok(v[9], ","); p; p = strtok(nullptr, ",")) cpus.push_back(atoi(p));
  if (shape == "setup") {
    Conn k(port);
    for (int r = 0; r < rels; ++r) {
      std::string t = "t" + std::to_string(r);
      k.Exec("CREATE TABLE " + t + " (id int64 PRIMARY KEY, a int64 NOT NULL, b int64 NOT NULL, c varchar(32) NOT NULL)");
      for (long i = 1; i <= rows;) { std::string q = "INSERT INTO " + t + " VALUES "; for (int j = 0; j < 500 && i <= rows; ++j, ++i) q += (j ? ",(" : "(") + std::to_string(i) + ",1,2,'abcdefghij')"; k.Exec(q); }
    }
    return 0;
  }
  std::atomic<int> up{0}; std::atomic<int> phase{0}; std::vector<uint64_t> done(conns), errs(conns); std::vector<std::vector<float>> lat(conns);
  std::vector<std::thread> th; std::vector<std::string> lasterr(conns);
  for (int i = 0; i < conns; ++i) th.emplace_back([&, i] {
    cpu_set_t s; CPU_ZERO(&s); CPU_SET(cpus[i % cpus.size()], &s); pthread_setaffinity_np(pthread_self(), sizeof s, &s);
    Conn k(port); std::string t = "t" + std::to_string(i % rels), sql;
    if (shape == "point") sql = "SELECT a, c FROM " + t + " WHERE id = ?";
    else if (shape == "update" || shape == "hot") sql = "UPDATE " + t + " SET a = ? WHERE id = ?";
    else if (shape == "insert") sql = "INSERT INTO " + t + " (a, b, c) VALUES (?, ?, 'abcdefghij')";
    else Die("shape");
    std::string e; k.Send(Frame(2, W().s("q").text(sql).b) + Frame(8)); if (!k.Ready(&e)) Die(e);
    std::mt19937_64 g(i + 7); long per = std::max<long>(1, rows / conns), base = per * i;
    auto one = [&] { int64_t x = g() >> 1;
      if (shape == "point") return Bound({1 + x % rows});
      if (shape == "update") return Bound({x % 1000, 1 + base + x % per});
      if (shape == "hot") return Bound({x % 1000, 1 + x % 64});
      return Bound({x % 1000, x % 77}); };
    std::vector<Clock::time_point> sent(depth); size_t w = 0;
    std::string first; for (int d = 0; d < depth; ++d) { first += one(); sent[d] = Clock::now(); } k.Send(first);
    ++up; 
    for (;;) {
      bool ok = k.Ready(&e); auto now = Clock::now(); int p = phase.load(std::memory_order_relaxed);
      if (p == 2) break;
      if (p == 1) { if (ok) ++done[i]; else { ++errs[i]; lasterr[i] = e; } if (lat[i].size() < 2000000) lat[i].push_back(std::chrono::duration<float, std::micro>(now - sent[w]).count()); }
      sent[w] = now; w = (w + 1) % depth; k.Send(one());
    }
    close(k.fd);
  });
  while (up < conns) usleep(1000);
  usleep(warm * 1e6); phase = 1; auto t0 = Clock::now(); usleep(secs * 1e6); phase = 2; double el = std::chrono::duration<double>(Clock::now() - t0).count();
  for (auto& x : th) x.join();
  uint64_t d = 0, er = 0; std::vector<float> l; for (int i = 0; i < conns; ++i) { d += done[i]; er += errs[i]; l.insert(l.end(), lat[i].begin(), lat[i].end()); }
  std::sort(l.begin(), l.end()); auto q = [&](double p) { return l.empty() ? 0.f : l[size_t(p * (l.size() - 1))]; };
  timespec ts; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
  printf("%.0f %lu %.1f %.1f %.1f %.1f\n", d / el, er, q(.25), q(.5), q(.95), q(.99));
  for (auto& x : lasterr) if (!x.empty()) { fprintf(stderr, "last error: %s\n", x.c_str()); break; }
}
