#include <iostream>
#include <fstream>
#include <sstream>
#include <map>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <mutex>
#include "Loader.h"
#include "JobSystem.h"
#include "../common/GameResult.h"
#include "../common/SatelliteView.h"
#include "../common/AbstractGameManager.h"
#include "../common/TankAlgorithm.h"
#include "../common/Player.h"

// --- helpers ---
static std::string nowStamp() {
  using namespace std::chrono;
  return std::to_string(duration_cast<milliseconds>(
      system_clock::now().time_since_epoch()).count());
}
static void usage(const std::string& why) {
  std::cerr << "Error: " << why << "\n\n"
    << "Comparative:\n  ./simulator_<ids> -comparative "
       "game_map=<file> game_managers_folder=<folder> "
       "algorithm1=<file.so> algorithm2=<file.so> [num_threads=<n>] [-verbose]\n\n"
    << "Competition:\n  ./simulator_<ids> -competition "
       "game_maps_folder=<folder> game_manager=<file.so> "
       "algorithms_folder=<folder> [num_threads=<n>] [-verbose]\n";
}

// --- minimal map snapshot (replace with your real one) ---
class TextMapView : public SatelliteView {
public:
  TextMapView(std::vector<std::string> g): g_(std::move(g)) { H=g_.size(); W=H?g_[0].size():0; }
  char getObjectAt(size_t x, size_t y) const override {
    if (y>=H || x>=W) return ' '; return g_[y][x];
  }
  size_t w() const { return W; } size_t h() const { return H; }
private:
  std::vector<std::string> g_;
  size_t W=0, H=0;
};
static std::unique_ptr<TextMapView> loadTxtMap(const std::string& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("Cannot open map file: " + path);
  std::vector<std::string> rows; std::string line;
  while (std::getline(in,line)) if (!line.empty()) rows.push_back(line);
  return std::make_unique<TextMapView>(rows);
}
///////// could be useful for above function!!!!
// bool GameManager::readBoard(const std::string& filename) {
//     std::ofstream errorFile("input_errors.txt");
//     if (!errorFile) {
//         std::cerr << "Error: Cannot open input_errors.txt for writing." << std::endl;
//         return false;
//     }

//     std::ifstream inputFile(filename);
//     if (!inputFile) {
//         errorFile << "Error: Cannot open input file: " << filename << std::endl;
//         return false;
//     }

//     std::string line;

//     // Skip Line 1: Map name / description
//     if (!std::getline(inputFile, line)) {
//         errorFile << "Error: Missing map name/description line." << std::endl;
//         return false;
//     }

//     // Read Lines 2–5: header info
//     int maxSteps = 0, numShells = 0, rows = 0, cols = 0;
//     std::regex reNum(R"(=\s*(\d+))");

//     for (int i = 0; i < 4; ++i) {
//         if (!std::getline(inputFile, line)) {
//             errorFile << "Error: Missing header line " << (i + 2) << std::endl;
//             return false;
//         }
//         line.erase(std::remove(line.begin(), line.end(), '\r'), line.end());
//         std::smatch m;
//         if (std::regex_search(line, m, reNum)) {
//             int value = std::stoi(m[1]);
//             if (i == 0) maxSteps = value;
//             if (i == 1) numShells = value;
//             if (i == 2) rows = value;
//             if (i == 3) cols = value;
//         } else {
//             errorFile << "Error: Invalid format in header line " << (i + 2) << ": " << line << std::endl;
//             return false;
//         }
//     }
//     this->maxSteps = maxSteps;

//     if (rows <= 0 || cols <= 0) {
//         errorFile << "Error: Invalid board dimensions (rows=" << rows << ", cols=" << cols << ")." << std::endl;
//         return false;
//     }

//     board = Board(cols, rows);
//     player1Tanks.clear();
//     player2Tanks.clear();
//     bool errorFound = false;
//     int row = 0;
//     if (verbose) {
//         std::cout<< "maxSteps: " << maxSteps << ", numShells: " << numShells << ", rows: " << rows << ", cols: " << cols << std::endl;
//     }
//     // Read the board lines
//     while (std::getline(inputFile, line) && row < rows) {
//         if ((int)line.size() < cols) line += std::string(cols - line.size(), ' ');
//         for (int col = 0; col < cols; ++col) {
//             char ch = line[col];
//             Tile& tile = board.getTile(col, row);
//             if (ch == '#') {
//                 board.placeWall(Position(col, row));
//             } else if (ch == '@') {
//                 board.placeMine(Position(col, row));
//             } else if (ch >= '0' && ch <= '9') {
//                 int playerId = (ch == '1' || ch == '0') ? 1 : 2;
//                 int tankIdx = (playerId == 1) ? player1Tanks.size() : player2Tanks.size();
//                 if (playerId == 1) {
//                     player1Tanks.emplace_back(1, tankIdx, Position(col, row), Direction::L, numShells);
//                     tile.setType(TileType::TANK1);
//                 } else {
//                     player2Tanks.emplace_back(2, tankIdx, Position(col, row), Direction::R, numShells);
//                     tile.setType(TileType::TANK2);
//                 }
//             } else if (ch == ' ' || ch == '\r' || ch == '\n') {
//                 tile.setType(TileType::EMPTY);
//             } else {
//                 errorFile << "Error: Unrecognized character '" << ch << "' at (" << row << "," << col << ")." << std::endl;
//                 errorFound = true;
//                 tile.setType(TileType::EMPTY); // treat as empty
//             }
//         }
//         ++row;
//     }

//     // Fill missing rows with empty tiles
//     while (row < rows) {
//         for (int col = 0; col < cols; ++col) {
//             board.getTile(col, row).setType(TileType::EMPTY);
//         }
//         ++row;
//     }

//     if (errorFound) return false;

//     // Create players + tank algorithms
//     std::cout << "Making Player 1" << std::endl;
//     player1 = playerFactory->create(1, cols, rows, maxSteps, numShells);  // ✅ width, height
//     std::cout << "Making Player 2" << std::endl;
//     player2 = playerFactory->create(2, cols, rows, maxSteps, numShells);  // ✅ width, height

//     tankAlgos1.clear();
//     tankAlgos2.clear();
//     for (const Tank& tank : player1Tanks) {
//         tankAlgos1.push_back(algoFactory->create(1, tank.getTankId()));
//     }
//     for (const Tank& tank : player2Tanks) {
//         tankAlgos2.push_back(algoFactory->create(2, tank.getTankId()));
//     }

//     return true;
// }

// --- args ---
struct Args {
  bool comparative=false, competition=false, verbose=false;
  std::map<std::string,std::string> kv;
  size_t num_threads=1;
};
static Args parseArgs(int argc, char** argv) {
  Args a;
  for (int i=1;i<argc;i++) {
    std::string t = argv[i];
    if (t=="-comparative") a.comparative=true;
    else if (t=="-competition") a.competition=true;
    else if (t=="-verbose") a.verbose=true;
    else if (t.rfind("num_threads=",0)==0) a.num_threads=std::stoul(t.substr(12));
    else {
      auto eq=t.find('='); if (eq==std::string::npos) throw std::runtime_error("Bad arg: "+t);
      a.kv.emplace(t.substr(0,eq), t.substr(eq+1));
    }
  }
  return a;
}

// --- one game ---
struct SingleRunInput {
  LoadedLib gmLib;
  LoadedLib algo1;
  LoadedLib algo2;
  std::shared_ptr<TextMapView> map;
  std::string mapName;
  bool verbose=false;
};
static GameResult runOne(const SingleRunInput& in) {
  if (in.gmLib.regs.gms.empty()) throw std::runtime_error("GM .so has no GameManager");
  if (in.algo1.regs.players.empty() || in.algo1.regs.algos.empty())
    throw std::runtime_error("algorithm1 missing Player or TankAlgorithm");
  if (in.algo2.regs.players.empty() || in.algo2.regs.algos.empty())
    throw std::runtime_error("algorithm2 missing Player or TankAlgorithm");

  auto gm = in.gmLib.regs.gms.front()(in.verbose);

  size_t max_steps = 5000;  // TODO: set properly
  size_t num_shells = 200;  // TODO: set properly

  auto P1 = in.algo1.regs.players.front()(1, /*x*/0, /*y*/0, max_steps, num_shells);
  auto P2 = in.algo2.regs.players.front()(2, /*x*/0, /*y*/0, max_steps, num_shells);

  std::string name1 = in.algo1.regs.label;
  std::string name2 = in.algo2.regs.label;

  auto f1 = [&](int pi,int ti){ return in.algo1.regs.algos.front()(pi,ti); };
  auto f2 = [&](int pi,int ti){ return in.algo2.regs.algos.front()(pi,ti); };

  return gm->run(
    in.map->w(), in.map->h(),
    *in.map, in.mapName,
    max_steps, num_shells,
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
  if (a.comparative == a.competition) { usage("Choose exactly one mode"); return 1; }

  size_t workers = (a.num_threads>=2 ? a.num_threads : 1);
  JobSystem pool(workers);

  if (a.comparative) {
    for (auto k: {"game_map","game_managers_folder","algorithm1","algorithm2"})
      if (!a.kv.count(k)) { usage(std::string("Missing ")+k); return 1; }

    auto map = loadTxtMap(a.kv["game_map"]);
    auto mapName = std::filesystem::path(a.kv["game_map"]).filename().string();

    // load inputs
    std::vector<LoadedLib> algoLibs;
    std::vector<LoadedLib> gmLibs;
    algoLibs.push_back(Loader::loadOneAlgo(a.kv["algorithm1"]));
    algoLibs.push_back(Loader::loadOneAlgo(a.kv["algorithm2"]));
    for (auto& f : Loader::listFiles(a.kv["game_managers_folder"], ".so"))
      gmLibs.push_back(Loader::loadOneGM(f));

    // schedule
    std::mutex mx;
    struct Row { std::string gmName; GameResult r; };
    std::vector<Row> rows;

    for (auto& gm : gmLibs) {
      SingleRunInput in{gm, algoLibs[0], algoLibs[1], map, mapName, a.verbose};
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
    std::string outPath = a.kv["game_managers_folder"] + "/comparative_results_" + nowStamp() + ".txt";
    std::ofstream out(outPath);
    bool toStdout = !out.good();
    std::ostream& os = toStdout ? std::cout : out;

    if (toStdout) std::cerr << "Warning: cannot create " << outPath << " — printing to stdout\n";
    os << "game_map=" << a.kv["game_map"] << "\n";
    os << "algorithm1=" << a.kv["algorithm1"] << "\n";
    os << "algorithm2=" << a.kv["algorithm2"] << "\n\n";

    bool firstBlock = true;
    for (auto& [key, gmNames] : groups) {
      if (!firstBlock) os << "\n";
      firstBlock = false;
      // line e: biggest list (we’re iterating map order, which is fine)
      for (size_t i=0;i<gmNames.size();++i) {
        if (i) os << ",";
        os << gmNames[i];
      }
      os << "\n";
      // f: result message — TODO: same format as assignment 2
      os << "RESULT: winner=" << key.winner << " reason=" << (int)key.reason << "\n";
      // g: rounds
      os << key.rounds << "\n";
      // h: final map
      for (auto& line : key.finalMap) os << line << "\n";
    }

    Loader::unloadAll(gmLibs);
    Loader::unloadAll(algoLibs);
    return 0;
  }

  if (a.competition) {
    for (auto k: {"game_maps_folder","game_manager","algorithms_folder"})
      if (!a.kv.count(k)) { usage(std::string("Missing ")+k); return 1; }

    auto maps = Loader::listFiles(a.kv["game_maps_folder"], ".txt"); // adjust suffix if needed
    if (maps.empty()) { usage("No maps found in game_maps_folder"); return 1; }

    std::vector<LoadedLib> gmLibs{ Loader::loadOneGM(a.kv["game_manager"]) };
    std::vector<LoadedLib> algoLibs;
    for (auto& f : Loader::listFiles(a.kv["algorithms_folder"], ".so"))
      algoLibs.push_back(Loader::loadOneAlgo(f));
    size_t N = algoLibs.size();
    if (N < 2) { usage("algorithms_folder must contain at least 2 .so files"); Loader::unloadAll(gmLibs); return 1; }

    // scoring
    std::map<std::string,int> score; // algo label -> points

    // rotation rule: for map k, i vs (i + 1 + k % (N-1)) % N
    std::mutex mx;
    for (size_t k=0; k<maps.size(); ++k) {
      auto map = loadTxtMap(maps[k]);
      auto mapName = std::filesystem::path(maps[k]).filename().string();

      for (size_t i=0; i<N; ++i) {
        size_t j = (i + 1 + (k % (N-1))) % N;
        // dedup: when N even and k == N/2 - 1, i vs j duplicates — only run when i < j
        if (N % 2 == 0 && k == N/2 - 1 && !(i < j)) continue;

        SingleRunInput in{ gmLibs.front(), algoLibs[i], algoLibs[j], map, mapName, a.verbose };
        pool.enqueue([&, in]{
          auto r = runOne(in);
          int p1=0, p2=0;
          if (r.winner == 1) { p1=3; }
          else if (r.winner == 2) { p2=3; }
          else { p1=1; p2=1; } // tie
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

    std::string outPath = a.kv["algorithms_folder"] + "/competition_" + nowStamp() + ".txt";
    std::ofstream out(outPath);
    bool toStdout = !out.good();
    std::ostream& os = toStdout ? std::cout : out;
    if (toStdout) std::cerr << "Warning: cannot create " << outPath << " — printing to stdout\n";

    os << "game_maps_folder=" << a.kv["game_maps_folder"] << "\n";
    os << "game_manager=" << a.kv["game_manager"] << "\n\n";
    for (auto& [name, pts] : table) os << name << " " << pts << "\n";

    Loader::unloadAll(gmLibs);
    Loader::unloadAll(algoLibs);
    return 0;
  }

  usage("unreachable"); return 1;
}
catch (const std::exception& e) {
  std::cerr << "Fatal: " << e.what() << "\n"; return 2;
}
