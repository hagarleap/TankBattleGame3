#include "Loader.h"
#include <dlfcn.h>
#include <dirent.h>
#include <stdexcept>
#include <filesystem>

static void* open_so(const std::string& p) {
  void* h = dlopen(p.c_str(), RTLD_NOW | RTLD_GLOBAL);
  if (!h) throw std::runtime_error(std::string("dlopen failed: ") + dlerror());
  return h;
}
static std::string basenameNoExt(const std::string& path) {
  return std::filesystem::path(path).stem().string();
}

LoadedLib Loader::loadOneAlgo(const std::string& soPath) {
  auto& R = Registry::instance();
  auto before = R.getCounts();
  void* h = open_so(soPath);
  LoadedLib out; out.handle=h; out.path=soPath;
  out.regs = R.sliceNew(before, basenameNoExt(soPath));
  if (out.regs.players.empty() || out.regs.algos.empty()) {
    dlclose(h);
    throw std::runtime_error("Algorithm .so registered incomplete factories: " + soPath);
  }
  return out;
}

LoadedLib Loader::loadOneGM(const std::string& soPath) {
  auto& R = Registry::instance();
  auto before = R.getCounts();
  void* h = open_so(soPath);
  LoadedLib out; out.handle=h; out.path=soPath;
  out.regs = R.sliceNew(before, basenameNoExt(soPath));
  if (out.regs.gms.empty()) {
    dlclose(h);
    throw std::runtime_error("GameManager .so registered no GM: " + soPath);
  }
  return out;
}

static bool hasSuffix(const std::string& s, const std::string& suf) {
  return s.size() >= suf.size() && s.compare(s.size()-suf.size(), suf.size(), suf)==0;
}

std::vector<std::string> Loader::listFiles(const std::string& folder, const std::string& suffix) {
  std::vector<std::string> v;
  DIR* d = opendir(folder.c_str());
  if (!d) return v;
  while (auto* e = readdir(d)) {
    std::string name = e->d_name;
    if (name=="." || name=="..") continue;
    if (hasSuffix(name, suffix)) v.push_back(folder + "/" + name);
  }
  closedir(d);
  return v;
}

void Loader::unloadAll(std::vector<LoadedLib>& libs) {
  for (auto& l : libs) if (l.handle) dlclose(l.handle);
  libs.clear();
}
