#pragma once
#include <string>
#include <vector>
#include "Registry.h"

struct LoadedLib {
  void* handle = nullptr;
  std::string path;
  RegisteredSet regs; // factories added by this .so
};

class Loader {
public:
  static LoadedLib loadOneAlgo(const std::string& soPath);
  static LoadedLib loadOneGM(const std::string& soPath);

  static std::vector<std::string> listFiles(const std::string& folder, const std::string& suffix);
  static void unloadAll(std::vector<LoadedLib>& libs);
};
