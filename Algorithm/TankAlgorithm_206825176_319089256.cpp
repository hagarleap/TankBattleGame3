#include <cstddef>
#include <memory>
#include <functional>
#include <queue>
#include <tuple>
#include <set>

#include "TankAlgorithm_206825176_319089256.h"
#include "UserCommon/MyBattleInfo.h"
#include "common/SatelliteView.h"
#include "common/ActionRequest.h"
#include "common/TankAlgorithmRegistration.h"



using namespace Algorithm_206825176_319089256;
REGISTER_TANK_ALGORITHM(TankAlgorithm_206825176_319089256);

TankAlgorithm_206825176_319089256::TankAlgorithm_206825176_319089256(int player_index, int tank_index) : boardWidth(0), boardHeight(0), playerIndex(player_index), tankIndex(tank_index) {}

int TankAlgorithm_206825176_319089256::getId() const {
    return tankIndex;
}

void TankAlgorithm_206825176_319089256::initShellsFromInfo(const BattleInfo& info) {
        if (!shells.has_value()) {
            if (auto* myInfo = dynamic_cast<const MyBattleInfo*>(&info)) {
                shells = myInfo->getRemainingShells();
            }
        }
    }

Direction TankAlgorithm_206825176_319089256::computeDirection(int dx, int dy) const {
    if (dx == 0 && dy < 0) return Direction::U;
    if (dx > 0 && dy < 0) return Direction::UR;
    if (dx > 0 && dy == 0) return Direction::R;
    if (dx > 0 && dy > 0) return Direction::DR;
    if (dx == 0 && dy > 0) return Direction::D;
    if (dx < 0 && dy > 0) return Direction::DL;
    if (dx < 0 && dy == 0) return Direction::L;
    if (dx < 0 && dy < 0) return Direction::UL;
    return dir;
}

ActionRequest TankAlgorithm_206825176_319089256::rotateToward(Direction from, Direction to) const {
        int fromIdx = static_cast<int>(from);
        int toIdx = static_cast<int>(to);
        int diff = (toIdx - fromIdx + 8) % 8; // rotate clockwise difference

        if (diff == 0) return ActionRequest::DoNothing;
        if (diff == 1) return ActionRequest::RotateRight45;
        if (diff == 2) return ActionRequest::RotateRight90;
        if (diff == 3) return ActionRequest::RotateLeft45;  // shorter than 5 right
        if (diff == 4) return ActionRequest::RotateRight90; // or left90, arbitrary
        if (diff == 5) return ActionRequest::RotateRight45; // back to 3
        if (diff == 6) return ActionRequest::RotateLeft90;
        if (diff == 7) return ActionRequest::RotateLeft45;

        return ActionRequest::DoNothing; // fallback
}

ActionRequest TankAlgorithm_206825176_319089256::getAction() {
    if (cooldownCounter > 0)
        cooldownCounter--;

    if (!plannedActions.empty()) {
        ActionRequest next = plannedActions.front();

        if (next == ActionRequest::MoveForward && latestEnemyPos.has_value() && latestSelfPos.has_value()) {
            int dx = ::dx(dir);
            int dy = ::dy(dir);
            int nx = wrap(latestSelfPos->first + dx, boardWidth);
            int ny = wrap(latestSelfPos->second + dy, boardHeight);
            if (nx == latestEnemyPos->first && ny == latestEnemyPos->second) {
                while (!plannedActions.empty()) plannedActions.pop();
                return ActionRequest::GetBattleInfo;
            }
            // Update our internal position
            latestSelfPos = {nx, ny};
        }

        plannedActions.pop();

        if (next == ActionRequest::Shoot) {
            if (shells && *shells > 0) {
                --(*shells);
                cooldownCounter = 4;
            } else next = ActionRequest::DoNothing;
        }

        if (next == ActionRequest::RotateRight90) dir = rotateR4(dir);
        else if (next == ActionRequest::RotateLeft90) dir = rotateL4(dir);
        else if (next == ActionRequest::RotateRight45) dir = rotateR8(dir);
        else if (next == ActionRequest::RotateLeft45) dir = rotateL8(dir);

        return next;
    }
    return ActionRequest::GetBattleInfo;
}

void TankAlgorithm_206825176_319089256::updateBattleInfo(BattleInfo& info) {
    initShellsFromInfo(info);
    const MyBattleInfo* myInfo = dynamic_cast<const MyBattleInfo*>(&info);
    if (!myInfo) return;

    plannedActions = std::queue<ActionRequest>();

    auto enemyOpt = myInfo->getEnemy();
    if (!enemyOpt.has_value()) return;
    auto [ex, ey] = enemyOpt.value();
    latestEnemyPos = {ex, ey};

    auto selfOpt = myInfo->getSelf();
    if (!selfOpt.has_value()) return;
    auto [myX, myY] = selfOpt.value();
    latestSelfPos = {myX, myY};

    const SatelliteView* view = myInfo->getSatelliteView();
    boardWidth = myInfo->getBoardWidth();
    boardHeight = myInfo->getBoardHeight();

    if (myInfo->shouldShoot()) {
        aimAndShoot(ex, ey, myX, myY);
        return;
    }

    struct Node {
        int x, y, dist;
        std::vector<ActionRequest> path;
        Direction dir;
    };
    std::queue<Node> q;
    std::set<std::tuple<int, int, int>> visited;
    q.push({myX, myY, 0, {}, dir});
    visited.insert(std::make_tuple(myX, myY, static_cast<int>(dir)));

    std::vector<ActionRequest> bestPath;
    bool pathFound = false;

    while (!q.empty()) {
        Node node = q.front(); q.pop();
        if (node.x == ex && node.y == ey) {
            bestPath = node.path;
            pathFound = true;
            break;
        }
        if (node.dist >= 20) continue;

        int dx = ::dx(node.dir);
        int dy = ::dy(node.dir);
        int nx = wrap(node.x + dx, (int)boardWidth);
        int ny = wrap(node.y + dy, (int)boardHeight);
        char obj = view->getObjectAt(nx, ny);

        // Allow moving into the enemy's cell only
        bool isTarget = (nx == ex && ny == ey);
        bool isBlocked = (obj == '#' || obj == '@' || obj == '%');
        bool isEnemyButNotTarget = (obj == '2' && !isTarget);

        if (!isBlocked && !isEnemyButNotTarget) {
            if (!visited.count(std::make_tuple(nx, ny, static_cast<int>(node.dir)))) {
                auto newPath = node.path; newPath.push_back(ActionRequest::MoveForward);
                q.push({nx, ny, node.dist + 1, newPath, node.dir});
                visited.insert(std::make_tuple(nx, ny, static_cast<int>(node.dir)));
            }
        }

        Direction dirs[4] = {
            rotateR4(node.dir), rotateL4(node.dir),
            rotateR8(node.dir), rotateL8(node.dir)
        };
        ActionRequest acts[4] = {
            ActionRequest::RotateRight90, ActionRequest::RotateLeft90,
            ActionRequest::RotateRight45, ActionRequest::RotateLeft45
        };
        for (int i = 0; i < 4; ++i) {
            if (!visited.count(std::make_tuple(node.x, node.y, static_cast<int>(dirs[i])))) {
                auto newPath = node.path; newPath.push_back(acts[i]);
                q.push({node.x, node.y, node.dist + 1, newPath, dirs[i]});
                visited.insert(std::make_tuple(node.x, node.y, static_cast<int>(dirs[i])));
            }
        }
    }

    if (!pathFound) {
        aimAndShoot(ex, ey, myX, myY);
        return;
    }

    for (size_t i = 0; i < bestPath.size() && i < 3; ++i) {
        plannedActions.push(bestPath[i]);
    }
}

void TankAlgorithm_206825176_319089256::aimAndShoot(int ex, int ey, int myX, int myY) {
    Direction desiredDir = computeDirection(ex - myX, ey - myY);
    Direction current = dir;
    int futureCooldown = cooldownCounter;

    for (int i = 0; i < 3; ++i) {
        ActionRequest rot = rotateToward(current, desiredDir);

        if (rot == ActionRequest::DoNothing) {
            if (futureCooldown == 0) {
                plannedActions.push(ActionRequest::Shoot);
            } else {
                plannedActions.push(ActionRequest::DoNothing);
            }
        } else {
            plannedActions.push(rot);
            switch (rot) {
                case ActionRequest::RotateRight45: current = rotateR8(current); break;
                case ActionRequest::RotateLeft45:  current = rotateL8(current); break;
                case ActionRequest::RotateRight90: current = rotateR4(current); break;
                case ActionRequest::RotateLeft90:  current = rotateL4(current); break;
                default: break;
            }
        }

        futureCooldown = std::max(0, futureCooldown - 1);
    }

    std::queue<ActionRequest> fixed;
    std::vector<ActionRequest> temp;

    while (!plannedActions.empty()) {
        temp.push_back(plannedActions.front());
        plannedActions.pop();
    }

    int simCooldown = cooldownCounter;
    for (size_t i = 0; i < temp.size(); ++i) {
        ActionRequest act = temp[i];
        if (act == ActionRequest::Shoot && simCooldown > 0) {
            fixed.push(ActionRequest::DoNothing);
        } else {
            fixed.push(act);
        }

        if (act != ActionRequest::GetBattleInfo)
            simCooldown = std::max(0, simCooldown - 1);

        if (act == ActionRequest::Shoot)
            simCooldown = 4;
    }

    plannedActions = fixed;
}
