#pragma once
#include <functional>
#include <vector>
#include <utility>
#include <unordered_map>
#include <unordered_set>

#include "UserCommon/Direction.h"

class BattleInfo; // fwd decl
class TankAlgorithm; // fwd decl
class SatelliteView; // fwd decl

#include "common/Player.h"

namespace Algorithm_206825176_319089256 {
using namespace UserCommon_206825176_319089256;

struct pair_hash {
    template <class T1, class T2>
    std::size_t operator()(const std::pair<T1, T2>& p) const {
        return std::hash<T1>()(p.first) ^ std::hash<T2>()(p.second << 1);
    }
};

class Player_206825176_319089256 : public Player {
public:
    Player_206825176_319089256(int player_index, size_t width, size_t height, size_t max_steps, size_t num_shells);

    void updateTankWithBattleInfo(TankAlgorithm& tank, SatelliteView& satellite_view) override;

protected:
    int playerIndex;
    size_t boardWidth;
    size_t boardHeight;
    size_t maxSteps;
    size_t numShells;

    std::unordered_map<int, std::pair<int, int>> tankPositions;
    std::unordered_set<std::pair<int, int>, pair_hash> assignedEnemies;
    std::unordered_set<std::pair<int, int>, pair_hash> prevEnemyLayout; // tracks last step enemies
    std::unordered_map<int, std::pair<int, int>> tankAssignments;


    std::pair<int, int> findClosestEnemy(std::pair<int, int> from,
                                         const std::vector<std::pair<int, int>>& enemies) const;

    static int toroidalDist(int a, int b, int max);
};

}