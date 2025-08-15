#include "MapLoader.h"

#include <filesystem>
#include <fstream>
#include <regex>
#include <algorithm>
#include <iostream>

namespace fs = std::filesystem;

// A self-contained snapshot that ALSO implements SatelliteView.
class ParsedMap final : public SatelliteView {
public:
  ParsedMap(std::string name,
            std::string path,
            size_t max_steps,
            size_t num_shells,
            size_t rows,
            size_t cols,
            std::vector<std::string>&& grid)
    : name_(std::move(name)), path_(std::move(path)),
      max_steps_(max_steps), num_shells_(num_shells),
      H_(rows), W_(cols), grid_(std::move(grid)) {}

  // SatelliteView API
  char getObjectAt(size_t x, size_t y) const override {
    if (y >= H_ || x >= W_) return ' ';
    return grid_[y][x];
  }

  // Accessors (internal use)
  const std::string& name() const { return name_; }
  size_t width()  const { return W_; }
  size_t height() const { return H_; }
  size_t maxSteps()  const { return max_steps_; }
  size_t numShells() const { return num_shells_; }

private:
  std::string name_, path_;
  size_t max_steps_{0}, num_shells_{0};
  size_t H_{0}, W_{0};
  std::vector<std::string> grid_;
};

static void log_line(std::ofstream& err, bool verbose, const std::string& s) {
  if (verbose) std::cout << s << "\n";
  if (err) err << s << "\n"; else std::cerr << s << "\n";
}

std::optional<MapBundle> MapLoader_load(const std::string& mapPath, bool verbose) {
  // Decide error file path: <mapdir>/<stem>_map_errors.txt (fallback ./map_errors.txt)
  fs::path mp(mapPath);
  fs::path errPath;
  try {
    errPath = mp.parent_path() / (mp.stem().string() + "_map_errors.txt");
  } catch (...) {
    errPath = fs::path("map_errors.txt");
  }

  std::ofstream err(errPath.string(), std::ios::out | std::ios::trunc);

  std::ifstream in(mapPath);
  if (!in) { log_line(err, verbose, "Error: cannot open map file: " + mapPath); return std::nullopt; }

  std::string line;

  // 1) name/desc (we expose filename as map logical name)
  if (!std::getline(in, line)) {
    log_line(err, verbose, "Error: missing map header line 1 (name/description).");
    return std::nullopt;
  }

  // helper: parse "key = number"
  auto parseHeaderNumber = [&](const char* what)->std::optional<size_t>{
    if (!std::getline(in, line)) {
      log_line(err, verbose, std::string("Error: missing map header line (") + what + ").");
      return std::nullopt;
    }
    line.erase(std::remove(line.begin(), line.end(), '\r'), line.end());
    static const std::regex re(R"(=\s*(\d+))");
    std::smatch m;
    if (!std::regex_search(line, m, re)) {
      log_line(err, verbose, std::string("Error: invalid header format for ") + what + ": " + line);
      return std::nullopt;
    }
    return static_cast<size_t>(std::stoul(m[1]));
  };

  auto max_steps  = parseHeaderNumber("max_steps");
  auto num_shells = parseHeaderNumber("num_shells");
  auto rows_opt   = parseHeaderNumber("rows");
  auto cols_opt   = parseHeaderNumber("cols");
  if (!max_steps || !num_shells || !rows_opt || !cols_opt) return std::nullopt;

  const size_t rows = *rows_opt, cols = *cols_opt;
  if (rows == 0 || cols == 0) {
    log_line(err, verbose, "Error: invalid board dimensions (rows/cols must be > 0).");
    return std::nullopt;
  }

  // Read/normalize grid
  std::vector<std::string> grid;
  grid.reserve(rows);
  size_t r = 0;
  while (std::getline(in, line) && r < rows) {
    line.erase(std::remove(line.begin(), line.end(), '\r'), line.end());
    if (line.size() < cols) { log_line(err, verbose, "Warning: row " + std::to_string(r) + " too short; padding."); line.append(cols - line.size(), ' '); }
    else if (line.size() > cols) { log_line(err, verbose, "Warning: row " + std::to_string(r) + " too long; truncating."); line.resize(cols); }

    bool warned_np = false;
    for (size_t c = 0; c < cols; ++c) {
      unsigned char ch = static_cast<unsigned char>(line[c]);
      if (ch < 32 && ch != ' ') {
        if (!warned_np) {
          log_line(err, verbose, "Warning: non-printable char fixed at row " + std::to_string(r) + ", col " + std::to_string(c));
          warned_np = true;
        }
        line[c] = ' ';
      }
    }

    grid.push_back(std::move(line));
    ++r;
  }
  while (grid.size() < rows) {
    log_line(err, verbose, "Warning: missing row " + std::to_string(grid.size()) + "; filling.");
    grid.emplace_back(cols, ' ');
  }

  if (verbose) {
    std::cout << "Parsed map '" << mp.filename().string()
              << "'  max_steps=" << *max_steps
              << "  num_shells=" << *num_shells
              << "  rows=" << rows << "  cols=" << cols << "\n";
  }

  // Build snapshot + bundle
  auto parsed = std::make_shared<ParsedMap>(
      mp.filename().string(), mapPath, *max_steps, *num_shells, rows, cols, std::move(grid));

  MapBundle bundle;
  bundle.view = parsed; // upcast to SatelliteView via inheritance
  bundle.name = mp.filename().string();
  bundle.width = parsed->width();
  bundle.height = parsed->height();
  bundle.max_steps = parsed->maxSteps();
  bundle.num_shells = parsed->numShells();
  return bundle;
}
