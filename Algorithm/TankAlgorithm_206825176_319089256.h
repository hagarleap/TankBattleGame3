#pragma once
#include "UserCommon/Direction.h"
#include "UserCommon/Board.h"
#include <iostream>
#include <cstddef>
#include <optional>
#include <queue>      // std::queue
#include <memory>
#include <functional>


enum class ActionRequest;
class BattleInfo; 
#include "common/TankAlgorithm.h"

namespace Algorithm_206825176_319089256 {
using namespace UserCommon_206825176_319089256;

class TankAlgorithm_206825176_319089256 : public TankAlgorithm {
public:
    TankAlgorithm_206825176_319089256(int player_index, int tank_index);

    ActionRequest getAction() override;
    void updateBattleInfo(BattleInfo& info) override;
    int getId() const;

private:
    Direction dir = Direction::L;
    std::queue<ActionRequest> plannedActions;
    void aimAndShoot(int ex, int ey, int myX, int myY);
    std::optional<std::pair<int, int>> latestEnemyPos;
    std::optional<std::pair<int, int>> latestSelfPos;
    size_t boardWidth = 0;
    size_t boardHeight = 0;
    int playerIndex = 0;
    int tankIndex = 0;

protected:
    int cooldownCounter = 0;
    std::optional<int> shells;

    void initShellsFromInfo(const BattleInfo& info);

    Direction computeDirection(int dx, int dy) const;


    ActionRequest rotateToward(Direction from, Direction to) const;


    inline int wrap(int val, int max) {
        return (val + max) % max;
    }
};

}