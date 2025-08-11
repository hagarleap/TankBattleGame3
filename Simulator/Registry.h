#pragma once
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <unordered_map>
#include "../common/TankAlgorithm.h"
#include "../common/Player.h"
#include "../common/AbstractGameManager.h"

struct RegisteredSet {
  // One .so might expose multiple of each; we keep all.
  std::vector<PlayerFactory> players;
  std::vector<TankAlgorithmFactory> algos;
  std::vector<GameManagerFactory> gms;
  std::string label; // we’ll set to .so filename base for printing
};

class Registry {
public:
  static Registry& instance();

  // Called by Registration constructors (global, thread-safe)
  void addPlayer(PlayerFactory f);
  void addAlgo(TankAlgorithmFactory f);
  void addGM(GameManagerFactory f);

  // For the Loader: snapshot counts before/after dlopen to isolate what came from that .so
  struct Counts { size_t players=0, algos=0, gms=0; };
  Counts getCounts() const;
  RegisteredSet sliceNew(const Counts& before, const std::string& label);

  // Pools (global) – useful for quick debugging, but you’ll usually consume per-so slices.
  std::vector<PlayerFactory> allPlayers;
  std::vector<TankAlgorithmFactory> allAlgos;
  std::vector<GameManagerFactory> allGMs;

private:
  Registry() = default;
  mutable std::mutex m_;
};
