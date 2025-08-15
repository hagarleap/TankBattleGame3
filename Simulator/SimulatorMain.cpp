#include <iostream>
#include <fstream>
#include <sstream>
#include <map>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <mutex>
#include <set>
#include "Loader.h"
#include "JobSystem.h"
#include "common/GameResult.h"
#include "common/SatelliteView.h"
#include "common/AbstractGameManager.h"
#include "common/TankAlgorithm.h"
#include "common/Player.h"
#include "MapLoader.h"


// --- helpers ---
static std::string nowStamp() {
  using namespace std::chrono;
  return std::to_string(duration_cast<milliseconds>(
      system_clock::now().time_since_epoch()).count());
}
static void usage(const std::string& why) {
  std::cerr << "Error: " << why << "\n\n"
    << "Comparative:\n  ./simulator_206825176_319089256 -comparative "
       "game_map=<file> game_managers_folder=<folder> "
       "algorithm1=<file.so> algorithm2=<file.so> [num_threads=<n>] [-verbose]\n\n"
    << "Competition:\n  ./simulator_206825176_319089256 -competition "
       "game_maps_folder=<folder> game_manager=<file.so> "
       "algorithms_folder=<folder> [num_threads=<n>] [-verbose]\n";
}

// --- tiny fs helpers ---
static bool file_exists_readable(const std::string& p) {
  std::ifstream in(p, std::ios::binary); return (bool)in;
}
template <typename Pred>
static bool dir_has_min(const std::string& dir, size_t need, Pred pred) {
  namespace fs = std::filesystem;
  std::error_code ec;
  if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) return false;
  size_t cnt = 0;
  for (const auto& e : fs::directory_iterator(dir, ec)) {
    if (ec) return false;
    if (!e.is_regular_file()) continue;
    if (pred(e.path())) { if (++cnt >= need) return true; }
  }
  return false;
}

// --- args ---
enum class Mode { None, Comparative, Competition };

struct Args {
  Mode mode = Mode::None;
  bool verbose=false;
  size_t num_threads=1;                 // missing or 1 => single-thread (main only)
  std::map<std::string,std::string> kv; // key=value, last one wins
  std::vector<std::string> errors;      // aggregated errors to show with usage
};

// strict key=value (no spaces around '=')
static bool parse_kv(const std::string& tok, std::string& k, std::string& v) {
  auto pos = tok.find('=');
  if (pos == std::string::npos) return false;
  k = tok.substr(0,pos); v = tok.substr(pos+1);
  if (k.empty() || v.empty()) return false;
  if (!k.empty() && std::isspace((unsigned char)k.back())) return false;
  if (!v.empty() && std::isspace((unsigned char)v.front())) return false;
  return true;
}

static Args parseArgs(int argc, char** argv) {
  Args a;
  std::vector<std::string> unknown_tokens;

  for (int i=1;i<argc;i++) {
    std::string tok = argv[i];

    if (tok == "-comparative") {
      if (a.mode == Mode::Competition) a.errors.push_back("Both -comparative and -competition provided");
      a.mode = Mode::Comparative; continue;
    }
    if (tok == "-competition") {
      if (a.mode == Mode::Comparative) a.errors.push_back("Both -comparative and -competition provided");
      a.mode = Mode::Competition; continue;
    }
    if (tok == "-verbose") { a.verbose = true; continue; }

    std::string k,v;
    if (!parse_kv(tok, k, v)) { unknown_tokens.push_back(tok); continue; }

    // last one wins
    a.kv[k] = v;
  }

  // unknown tokens → error
  for (auto& t : unknown_tokens) a.errors.push_back("Unsupported token: " + t);

  // validate allowed keys per mode
  auto is_uint = [](const std::string& s)->bool {
    if (s.empty()) return false;
    for (unsigned char c : s) if (!std::isdigit(c)) return false;
    return true;
  };

  if (a.mode == Mode::None) a.errors.push_back("Missing required mode (-comparative or -competition)");

  // required sets + per‑key checks
  auto need = [&](const char* k){
    if (!a.kv.count(k)) a.errors.push_back(std::string("Missing ")+k);
  };

  if (a.mode == Mode::Comparative) {
    // unknown keys in this mode
    static const std::set<std::string> allowed = {
      "game_map","game_managers_folder","algorithm1","algorithm2","num_threads"
    };
    for (auto& [k,_] : a.kv) if (!allowed.count(k)) a.errors.push_back("Unsupported argument: " + k);

    need("game_map");
    need("game_managers_folder");
    need("algorithm1");
    need("algorithm2");

    if (a.kv.count("game_map") && !file_exists_readable(a.kv["game_map"]))
      a.errors.push_back("File not found/unreadable: game_map=" + a.kv["game_map"]);
    if (a.kv.count("algorithm1") && !file_exists_readable(a.kv["algorithm1"]))
      a.errors.push_back("File not found/unreadable: algorithm1=" + a.kv["algorithm1"]);
    if (a.kv.count("algorithm2") && !file_exists_readable(a.kv["algorithm2"]))
      a.errors.push_back("File not found/unreadable: algorithm2=" + a.kv["algorithm2"]);
    if (a.kv.count("game_managers_folder")) {
      auto looks_so = [](const std::filesystem::path& p){ return p.extension()==".so"; };
      if (!dir_has_min(a.kv["game_managers_folder"], 1, looks_so))
        a.errors.push_back("Folder missing or contains no GameManager .so: game_managers_folder=" + a.kv["game_managers_folder"]);
    }
  }
  else if (a.mode == Mode::Competition) {
    static const std::set<std::string> allowed = {
      "game_maps_folder","game_manager","algorithms_folder","num_threads"
    };
    for (auto& [k,_] : a.kv) if (!allowed.count(k)) a.errors.push_back("Unsupported argument: " + k);

    need("game_maps_folder");
    need("game_manager");
    need("algorithms_folder");

    if (a.kv.count("game_manager") && !file_exists_readable(a.kv["game_manager"]))
      a.errors.push_back("File not found/unreadable: game_manager=" + a.kv["game_manager"]);

    if (a.kv.count("game_maps_folder")) {
      auto looks_map = [](const std::filesystem::path& p){
        std::error_code ec; if (!std::filesystem::is_regular_file(p,ec)) return false;
        return std::filesystem::file_size(p,ec) > 0; // “plausible” map
      };
      if (!dir_has_min(a.kv["game_maps_folder"], 1, looks_map))
        a.errors.push_back("Folder missing or has zero plausible maps: game_maps_folder=" + a.kv["game_maps_folder"]);
    }
    if (a.kv.count("algorithms_folder")) {
      auto looks_so = [](const std::filesystem::path& p){ return p.extension()==".so"; };
      // need at least 2 .so
      size_t cnt_ok = 0;
      namespace fs = std::filesystem;
      std::error_code ec;
      if (!fs::exists(a.kv["algorithms_folder"], ec) || !fs::is_directory(a.kv["algorithms_folder"], ec)) {
        a.errors.push_back("Folder missing/unreadable: algorithms_folder=" + a.kv["algorithms_folder"]);
      } else {
        for (const auto& e : fs::directory_iterator(a.kv["algorithms_folder"], ec))
          if (!ec && e.is_regular_file() && looks_so(e.path())) ++cnt_ok;
        if (cnt_ok < 2) a.errors.push_back("algorithms_folder must contain at least 2 .so files");
      }
    }
  }

  // num_threads (optional)
  if (auto it=a.kv.find("num_threads"); it!=a.kv.end()) {
    if (!is_uint(it->second) || it->second=="0")
      a.errors.push_back("num_threads must be a positive integer");
    else
      a.num_threads = std::stoul(it->second);
  }

  return a;
}

// --- one game ---
struct SingleRunInput {
  LoadedLib gmLib;
  LoadedLib algo1;
  LoadedLib algo2;
  std::shared_ptr<SatelliteView> map;
  std::string mapName;
  size_t map_width = 0;
  size_t map_height = 0;
  size_t max_steps = 0;
  size_t num_shells = 0;

  bool verbose = false;
};


static GameResult runOne(const SingleRunInput& in) {
  if (in.gmLib.regs.gms.empty()) throw std::runtime_error("GM .so has no GameManager");
  if (in.algo1.regs.players.empty() || in.algo1.regs.algos.empty())
    throw std::runtime_error("algorithm1 missing Player or TankAlgorithm");
  if (in.algo2.regs.players.empty() || in.algo2.regs.algos.empty())
    throw std::runtime_error("algorithm2 missing Player or TankAlgorithm");

  auto gm = in.gmLib.regs.gms.front()(in.verbose);

  auto P1 = in.algo1.regs.players.front()(1, 0, 0, in.max_steps, in.num_shells);
  auto P2 = in.algo2.regs.players.front()(2, 0, 0, in.max_steps, in.num_shells);

  std::string name1 = in.algo1.regs.label;
  std::string name2 = in.algo2.regs.label;
  auto f1 = [&](int pi,int ti){ return in.algo1.regs.algos.front()(pi,ti); };
  auto f2 = [&](int pi,int ti){ return in.algo2.regs.algos.front()(pi,ti); };

  return gm->run(
    in.map_width, in.map_height,     // <— no cast needed
    *in.map, in.mapName,
    in.max_steps, in.num_shells,
    *P1, name1, *P2, name2,
    f1, f2
  );
}

// --- comparative output grouping key (winner, reason, rounds, final map) ---
struct CompactFinal {
  int winner;
  GameResult::Reason reason;
  size_t rounds;
  std::vector<std::string> finalMap; // TODO: generate from GameResult.gameState
  bool operator<(const CompactFinal& o) const {
    if (winner!=o.winner) return winner<o.winner;
    if ((int)reason!=(int)o.reason) return (int)reason<(int)o.reason;
    if (rounds!=o.rounds) return rounds<o.rounds;
    return finalMap<o.finalMap;
  }
};


// --- main ---
int main(int argc, char** argv) try {
  Args a = parseArgs(argc, argv);

  // One usage with all issues, then exit.
  if (!a.errors.empty()) {
    std::ostringstream oss;
    for (const auto& e : a.errors) oss << "- " << e << "\n";
    usage(oss.str());
    return 1;
  }

  // Threading model: missing or =1 -> single-thread (main only) => 0 workers.
  size_t worker_threads = (a.num_threads >= 2 ? a.num_threads : 0);
  JobSystem pool(worker_threads);

  if (a.mode == Mode::Comparative) {
    auto mb = MapLoader_load(a.kv.at("game_map"), a.verbose);
    if (!mb) { usage("Map parse failed for " + a.kv.at("game_map")); return 1; }

    // load inputs
    std::vector<LoadedLib> algoLibs;
    std::vector<LoadedLib> gmLibs;
    algoLibs.push_back(Loader::loadOneAlgo(a.kv.at("algorithm1")));
    algoLibs.push_back(Loader::loadOneAlgo(a.kv.at("algorithm2")));
    for (auto& f : Loader::listFiles(a.kv.at("game_managers_folder"), ".so"))
      gmLibs.push_back(Loader::loadOneGM(f));

    // schedule
    std::mutex mx;
    struct Row { std::string gmName; GameResult r; };
    std::vector<Row> rows;

    for (auto& gm : gmLibs) {
      SingleRunInput in{
        gm, algoLibs[0], algoLibs[1],
        mb->view,
        mb->name,
        mb->width,
        mb->height,
        mb->max_steps,
        mb->num_shells,
        a.verbose
      };
      pool.enqueue([&, in]{
        auto r = runOne(in);
        std::lock_guard<std::mutex> lk(mx);
        rows.push_back({in.gmLib.regs.label, std::move(r)});
      });
    }
    pool.waitIdle();

    // group identical results (by CompactFinal). For finalMap, you must serialize r.gameState.
    std::map<CompactFinal, std::vector<std::string>> groups;
    auto toFinal = [&](const GameResult& r)->CompactFinal{
      CompactFinal c{r.winner, r.reason, r.rounds, {}};
      // TODO: fill c.finalMap from r.gameState (iterate width/height and push lines)
      return c;
    };
    for (auto& row : rows) groups[toFinal(row.r)].push_back(row.gmName);

    // write file (or stdout fallback)
    std::string outPath = a.kv.at("game_managers_folder") + "/comparative_results_" + nowStamp() + ".txt";
    std::ofstream out(outPath);
    bool toStdout = !out.good();
    std::ostream& os = toStdout ? std::cout : out;

    if (toStdout) std::cerr << "Warning: cannot create " << outPath << " — printing to stdout\n";
    os << "game_map=" << a.kv.at("game_map") << "\n";
    os << "algorithm1=" << a.kv.at("algorithm1") << "\n";
    os << "algorithm2=" << a.kv.at("algorithm2") << "\n\n";

    bool firstBlock = true;
    for (auto& [key, gmNames] : groups) {
      if (!firstBlock) os << "\n";
      firstBlock = false;
      // e) biggest list of GM names for this identical result
      for (size_t i=0;i<gmNames.size();++i) {
        if (i) os << ",";
        os << gmNames[i];
      }
      os << "\n";
      // f) result message — TODO: same format as assignment 2
      os << "RESULT: winner=" << key.winner << " reason=" << (int)key.reason << "\n";
      // g) rounds
      os << key.rounds << "\n";
      // h) final map
      for (auto& line : key.finalMap) os << line << "\n";
    }

    Loader::unloadAll(gmLibs);
    Loader::unloadAll(algoLibs);
    return 0;
  }

  if (a.mode == Mode::Competition) {
    // (Parse already validated folders/files; no need to re-check here.)
    auto maps = Loader::listFiles(a.kv.at("game_maps_folder"), ".txt"); // adjust suffix if needed

    std::vector<LoadedLib> gmLibs{ Loader::loadOneGM(a.kv.at("game_manager")) };
    std::vector<LoadedLib> algoLibs;
    for (auto& f : Loader::listFiles(a.kv.at("algorithms_folder"), ".so"))
      algoLibs.push_back(Loader::loadOneAlgo(f));
    size_t N = algoLibs.size();

    // scoring
    std::map<std::string,int> score; // algo label -> points

    // rotation rule: for map k, i vs (i + 1 + k % (N-1)) % N
    std::mutex mx;
    for (size_t k=0; k<maps.size(); ++k) {
      auto mb = MapLoader_load(maps[k], a.verbose);
      if (!mb) { std::cerr << "Skipping bad map: " << maps[k] << "\n"; continue; }

      for (size_t i=0; i<N; ++i) {
        size_t j = (i + 1 + (k % (N-1))) % N;
        if (N % 2 == 0 && k == N/2 - 1 && !(i < j)) continue;

        SingleRunInput in{
          gmLibs.front(), algoLibs[i], algoLibs[j],
          mb->view,
          mb->name,
          mb->width,        
          mb->height,       
          mb->max_steps,
          mb->num_shells,
          a.verbose
        };
        
        pool.enqueue([&, in]{
          auto r = runOne(in);
          int p1=0, p2=0;
          if (r.winner == 1) { p1=3; }
          else if (r.winner == 2) { p2=3; }
          else { p1=1; p2=1; }
          std::lock_guard<std::mutex> lk(mx);
          score[in.algo1.regs.label] += p1;
          score[in.algo2.regs.label] += p2;
        });
      }
    }
    pool.waitIdle();

    // dump sorted table
    std::vector<std::pair<std::string,int>> table(score.begin(), score.end());
    std::sort(table.begin(), table.end(), [](auto& a, auto& b){
      if (a.second != b.second) return a.second > b.second;
      return a.first < b.first;
    });

    std::string outPath = a.kv.at("algorithms_folder") + "/competition_" + nowStamp() + ".txt";
    std::ofstream out(outPath);
    bool toStdout = !out.good();
    std::ostream& os = toStdout ? std::cout : out;
    if (toStdout) std::cerr << "Warning: cannot create " << outPath << " — printing to stdout\n";

    os << "game_maps_folder=" << a.kv.at("game_maps_folder") << "\n";
    os << "game_manager=" << a.kv.at("game_manager") << "\n\n";
    for (auto& [name, pts] : table) os << name << " " << pts << "\n";

    Loader::unloadAll(gmLibs);
    Loader::unloadAll(algoLibs);
    return 0;
  }

  usage("unreachable");
  return 1;
}
catch (const std::exception& e) {
  std::cerr << "Fatal: " << e.what() << "\n"; 
  return 2;
}
