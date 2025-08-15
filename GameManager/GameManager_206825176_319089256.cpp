#include <memory>
#include <functional>
#include <iostream>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <regex>


#include "GameManager_206825176_319089256.h"
#include "UserCommon/GameSatelliteView.h"
#include "UserCommon/ActionRequestUtils.h"
#include "UserCommon/TimeUtil.h"
#include "common/GameResult.h" 
#include "common/GameManagerRegistration.h"

using namespace GameManager_206825176_319089256;
REGISTER_GAME_MANAGER(MyGameManager_206825176_319089256);

MyGameManager_206825176_319089256::MyGameManager_206825176_319089256(bool verbose) : board(1, 1), verbose(verbose) {}

// Helper struct to track tank status for output
struct TankOutputStatus {
    bool alive = true;
    bool killedThisStep = false;
    bool ignored = false;
    std::string lastAction;
};

static bool isDigitTank(char c) { return c >= '0' && c <= '9'; }

void MyGameManager_206825176_319089256::initFromSatellite(const ::SatelliteView& map, size_t width, size_t height, size_t num_shells) {
    board = Board(width, height);
    player1Tanks.clear();
    player2Tanks.clear();
    shells.clear();
    gameOver = false;
    resultMessage.clear();
    log.clear();
    stepCounter = 0;

    for (size_t y = 0; y < height; ++y) {
        for (size_t x = 0; x < width; ++x) {
            char ch = map.getObjectAt(x, y);
            Tile& tile = board.getTile((int)x, (int)y);

            switch (ch) {
                case '#': board.placeWall(Position((int)x, (int)y)); break;
                case '@': board.placeMine(Position((int)x, (int)y)); break;
                case ' ': /* empty */ tile.setType(TileType::EMPTY); break;
                default:
                    if (isDigitTank(ch)) {
                        int playerId = (ch == '0' || ch == '1') ? 1 : 2;
                        int idx = (playerId == 1) ? (int)player1Tanks.size()
                                                  : (int)player2Tanks.size();
                        if (playerId == 1) {
                            player1Tanks.emplace_back(1, idx, Position((int)x, (int)y), Direction::L, (int)num_shells);
                            board.getTile((int)x, (int)y).setType(TileType::TANK1);
                        } else {
                            player2Tanks.emplace_back(2, idx, Position((int)x, (int)y), Direction::R, (int)num_shells);
                            board.getTile((int)x, (int)y).setType(TileType::TANK2);
                        }
                    } else {
                        // Anything else: treat as empty
                        tile.setType(TileType::EMPTY);
                    }
                    break;
            }
        }
    }
}

GameResult MyGameManager_206825176_319089256::run(
    size_t map_width, size_t map_height,
    const ::SatelliteView& map,
    std::string map_name,
    size_t max_steps, size_t num_shells,
    ::Player& p1, std::string name1,
    ::Player& p2, std::string name2,
    ::TankAlgorithmFactory p1_algo_factory,
    ::TankAlgorithmFactory p2_algo_factory)
{
    (void)map_name;
    (void)name1;
    (void)name2;

    // === 1. Init board/tanks from snapshot ===
    this->maxSteps = max_steps;
    initFromSatellite(map, map_width, map_height, num_shells);

    player1 = &p1;
    player2 = &p2;

    tankAlgos1.clear();
    tankAlgos2.clear();
    for (const Tank& t : player1Tanks)
        tankAlgos1.push_back(p1_algo_factory(1, t.getTankId()));
    for (const Tank& t : player2Tanks)
        tankAlgos2.push_back(p2_algo_factory(2, t.getTankId()));

    // === 2. Build timestamped output file ===
    const std::string stamped =
        "output_" + UserCommon_206825176_319089256::make_timestamp_suffix_utc() + ".txt";

    // === 3. Initialize GameResult instance ===
    GameResult gr{};                 // zero-init
    gr.remaining_tanks.resize(2);    // we know we want [p1, p2]

    gr.rounds = runLoop(stamped, gr);  // runLoop fills winner, reason, remaining_tanks, gameState, and may also set rounds; we can keep this assignment or let runLoop set it.

    return gr; // NRVO/move
}


size_t MyGameManager_206825176_319089256::runLoop(const std::string& outputFile, GameResult& out) {
    // Prepare output status for all tanks in board order
    std::vector<TankOutputStatus> tankStatus;
    for (size_t i = 0; i < player1Tanks.size(); ++i) tankStatus.push_back({true, false, false, ""});
    for (size_t i = 0; i < player2Tanks.size(); ++i) tankStatus.push_back({true, false, false, ""});
    std::vector<std::string> outputLines;
    int round = 0;
    int noShellsCounter = 0;
    const int NO_SHELLS_TIE_STEPS = 40;
    while (!gameOver && stepCounter < maxSteps*2) {
        moveShells();
        checkCollisions();
        if (stepCounter%2 == 0) {
            // --- Output logging for this round ---
            std::vector<std::string> actionsThisRound;
            std::vector<ActionRequest> actions1, actions2;
            // Player 1 tanks
            for (size_t i = 0; i < player1Tanks.size(); ++i) {
                Tank& tank = player1Tanks[i];
                TankOutputStatus& status = tankStatus[i];
                std::string actionStr;
                ActionRequest action = ActionRequest::DoNothing;
                if (!status.alive) {
                    actionStr = "killed";
                } else {
                    auto& algo = tankAlgos1[i];
                    action = algo->getAction();
                    if (verbose) {
                        std::cout << "Player 1 Tank " << tank.getTankId() << " action: " << to_string(action) << std::endl;
                    }
                    
                    actionStr = to_string(action);
                    if (tank.isWaitingForBackward() && action != ActionRequest::MoveForward) {
                        actionStr += " (ignored)";
                        status.ignored = true;
                    }
                    if (!tank.isAlive()) {
                        actionStr += status.ignored ? " (killed)" : " (killed)";
                        status.alive = false;
                        status.killedThisStep = true;
                    } else {
                        status.killedThisStep = false;
                    }
                }
                actions1.push_back(action);
                actionsThisRound.push_back(actionStr);
                status.lastAction = actionStr;
                status.ignored = false;
            }
            // Player 2 tanks
            for (size_t i = 0; i < player2Tanks.size(); ++i) {
                Tank& tank = player2Tanks[i];
                TankOutputStatus& status = tankStatus[player1Tanks.size() + i];
                std::string actionStr;
                ActionRequest action = ActionRequest::DoNothing;
                if (!status.alive) {
                    actionStr = "killed";
                } else {
                    auto& algo = tankAlgos2[i];
                    action = algo->getAction();
                    if (verbose) {
                        std::cout << "Player 2 Tank " << tank.getTankId() << " action: " << to_string(action) << std::endl;
                    }
                    actionStr = to_string(action);
                    if (tank.isWaitingForBackward() && action != ActionRequest::MoveForward) {
                        actionStr += " (ignored)";
                        status.ignored = true;
                    }
                    if (!tank.isAlive()) {
                        actionStr += status.ignored ? " (killed)" : " (killed)";
                        status.alive = false;
                        status.killedThisStep = true;
                    } else {
                        status.killedThisStep = false;
                    }
                }
                actions2.push_back(action);
                actionsThisRound.push_back(actionStr);
                status.lastAction = actionStr;
                status.ignored = false;
            }
            // Join actions for this round
            std::ostringstream oss;
            for (size_t i = 0; i < actionsThisRound.size(); ++i) {
                if (i > 0) oss << ", ";
                oss << actionsThisRound[i];
            }
            outputLines.push_back(oss.str());
            // --- End output logging for this round ---
            if (verbose) {
                std::cout << "Step " << round << std::endl;
                printBoard();
                std::cout << "----------------------" << std::endl;
            }
            tick(actions1, actions2);
            checkCollisions();
            ++round;
        }
        updateBoard();
        // Check win/tie conditions 
        bool anyAlive1 = std::any_of(player1Tanks.begin(), player1Tanks.end(), [](const Tank& t){ return t.isAlive(); });
        bool anyAlive2 = std::any_of(player2Tanks.begin(), player2Tanks.end(), [](const Tank& t){ return t.isAlive(); });
        bool allShellsUsed = std::all_of(player1Tanks.begin(), player1Tanks.end(), [](const Tank& t){ return t.getShellsLeft() == 0 || !t.isAlive(); }) &&
                             std::all_of(player2Tanks.begin(), player2Tanks.end(), [](const Tank& t){ return t.getShellsLeft() == 0 || !t.isAlive(); });
        if (allShellsUsed) {
            ++noShellsCounter;
        } else {
            noShellsCounter = 0;
        }
        if (!anyAlive1 && !anyAlive2) {
            gameOver = true;
            out.winner = 0;
            out.reason = GameResult::ALL_TANKS_DEAD;
            resultMessage = "Tie, both players have zero tanks";
        } else if (!anyAlive1) {
            gameOver = true;
            out.winner = 2;
            out.reason = GameResult::ALL_TANKS_DEAD;
            int alive2 = std::count_if(player2Tanks.begin(), player2Tanks.end(), [](const Tank& t){ return t.isAlive(); });
            resultMessage = "Player 2 won with " + std::to_string(alive2) + " tanks still alive";
        } else if (!anyAlive2) {
            gameOver = true;
            out.winner = 1;
            out.reason = GameResult::ALL_TANKS_DEAD;
            int alive1 = std::count_if(player1Tanks.begin(), player1Tanks.end(), [](const Tank& t){ return t.isAlive(); });
            resultMessage = "Player 1 won with " + std::to_string(alive1) + " tanks still alive";
        } else if (noShellsCounter >= NO_SHELLS_TIE_STEPS) {
            gameOver = true;
            out.winner = 0;
            out.reason = GameResult::ZERO_SHELLS;
            resultMessage = "Tie, both players have zero shells for " + std::to_string(NO_SHELLS_TIE_STEPS) + " steps";
        }
        ++stepCounter;
    }
    if (!gameOver) {
        out.winner = 0;
        out.reason = GameResult::MAX_STEPS;
        int alive1 = std::count_if(player1Tanks.begin(), player1Tanks.end(), [](const Tank& t){ return t.isAlive(); });
        int alive2 = std::count_if(player2Tanks.begin(), player2Tanks.end(), [](const Tank& t){ return t.isAlive(); });
        resultMessage = "Tie, reached max steps = " + std::to_string(maxSteps) + ", player 1 has " + std::to_string(alive1) + " tanks, player 2 has " + std::to_string(alive2) + " tanks";
    }

    // counts & rounds:
    out.remaining_tanks[0] = std::count_if(player1Tanks.begin(), player1Tanks.end(),
                                        [](const Tank& t){ return t.isAlive(); });
    out.remaining_tanks[1] = std::count_if(player2Tanks.begin(), player2Tanks.end(),
                                        [](const Tank& t){ return t.isAlive(); });

    // Final snapshot
    out.gameState = std::make_unique<GameSatelliteView>(
        board, player1Tanks, player2Tanks, shells, -1, -1, -1);

    // Rounds
    out.rounds = static_cast<size_t>(round);

    // Write file
    std::ofstream outFile(outputFile);
    for (const auto& line : outputLines) outFile << line << "\n";
    outFile << resultMessage << "\n";

    return out.rounds;
}

void MyGameManager_206825176_319089256::tick(const std::vector<ActionRequest>& actions1, const std::vector<ActionRequest>& actions2) {
    // Player 1
    for (size_t i = 0; i < player1Tanks.size(); ++i) {
        Tank& tank = player1Tanks[i];
        if (!tank.isAlive()) continue;
        ActionRequest action = (i < actions1.size()) ? actions1[i] : ActionRequest::DoNothing;
        bool success = true;
        if (action == ActionRequest::GetBattleInfo) {
            GameSatelliteView satelliteView(
                board, player1Tanks, player2Tanks, shells,
                tank.getPosition().x, tank.getPosition().y, tank.getPlayerId()
            );
            player1->updateTankWithBattleInfo(*tankAlgos1[i], satelliteView);
            recordAction(tank.getPlayerId(), tank.getTankId(), action, success);
            tank.tickCooldown();
            continue;
        }
        if (tank.isWaitingForBackward()) {
            if (action == ActionRequest::MoveForward) {
                tank.cancelBackward();
            } else {
                success = false;
                recordAction(tank.getPlayerId(), tank.getTankId(), action, success);
                tank.stepBackwardTimer();
                tank.clearJustMovedBackwardFlag();
                continue;
            }
        }
        if (tank.isReadyToMoveBackward()) {
            Position backPos = board.wrapPosition(tank.getPosition().move(opposite(tank.getDirection()), 1));
            Tile& targetTile = board.getTile(backPos);
            if (targetTile.isWall()) {
                success = false;
            } else {
                tank.moveBackward(board);
            }
            recordAction(tank.getPlayerId(), tank.getTankId(), action, success);
            tank.tickCooldown();
            continue;
        }
        if (action == ActionRequest::MoveBackward) {
            tank.requestBackward();
            success = true;
            recordAction(tank.getPlayerId(), tank.getTankId(), action, success);
            tank.tickCooldown();
            continue;
        }
        handleActionRequest(tank, action);
        if (tank.hasJustMovedBackward() && action != ActionRequest::MoveBackward) {
            tank.resetBackwardState();
        }
    }
    // Player 2
    for (size_t i = 0; i < player2Tanks.size(); ++i) {
        Tank& tank = player2Tanks[i];
        if (!tank.isAlive()) continue;
        ActionRequest action = (i < actions2.size()) ? actions2[i] : ActionRequest::DoNothing;
        bool success = true;
        if (action == ActionRequest::GetBattleInfo) {
            GameSatelliteView satelliteView(
                board, player1Tanks, player2Tanks, shells,
                tank.getPosition().x, tank.getPosition().y, tank.getPlayerId()
            );
            player2->updateTankWithBattleInfo(*tankAlgos2[i], satelliteView);
            recordAction(tank.getPlayerId(), tank.getTankId(), action, success);
            tank.tickCooldown();
            continue;
        }
        if (tank.isWaitingForBackward()) {
            if (action == ActionRequest::MoveForward) {
                tank.cancelBackward();
            } else {
                success = false;
                recordAction(tank.getPlayerId(), tank.getTankId(), action, success);
                tank.stepBackwardTimer();
                tank.clearJustMovedBackwardFlag();
                continue;
            }
        }
        if (tank.isReadyToMoveBackward()) {
            Position backPos = board.wrapPosition(tank.getPosition().move(opposite(tank.getDirection()), 1));
            Tile& targetTile = board.getTile(backPos);
            if (targetTile.isWall()) {
                success = false;
            } else {
                tank.moveBackward(board);
            }
            recordAction(tank.getPlayerId(), tank.getTankId(), action, success);
            tank.tickCooldown();
            continue;
        }
        if (action == ActionRequest::MoveBackward) {
            tank.requestBackward();
            success = true;
            recordAction(tank.getPlayerId(), tank.getTankId(), action, success);
            tank.tickCooldown();
            continue;
        }
        handleActionRequest(tank, action);
        if (tank.hasJustMovedBackward() && action != ActionRequest::MoveBackward) {
            tank.resetBackwardState();
        }
    }
}


void MyGameManager_206825176_319089256::handleActionRequest(Tank& tank, ActionRequest& action) {
    if (!tank.isAlive()) return;

    bool success = true;
    switch (action) {
        case ActionRequest::Shoot:
            if (tank.canShoot()) {
                tank.onShoot();
                shells.emplace_back(board.wrapPosition(tank.getPosition().move(tank.getDirection())), tank.getDirection());
            } else {
                success = false;
            }
            break;

        case ActionRequest::MoveForward: {
            Position newPos = board.wrapPosition(tank.getPosition().move(tank.getDirection(), 1));
            Tile& targetTile = board.getTile(newPos);
            // Don't move if wall or tank ahead — mines/shells handled in checkCollisions
            if (targetTile.isWall()) {
                success = false;
            } else {
                tank.moveForward(board);  
            }
            break;
        }

        case ActionRequest::MoveBackward: {
            if (tank.isWaitingForBackward()) {
                // Already waiting, ignore
                success = false;
            } else if (tank.isReadyToMoveBackward()) {
                Position backPos = board.wrapPosition(tank.getPosition().move(opposite(tank.getDirection()), 1));
                Tile& targetTile = board.getTile(backPos);
                if (targetTile.isWall()) {
                    success = false;
                } else {
                    tank.moveBackward(board);
                }
                tank.resetBackwardState();
            } else {
                tank.requestBackward();
            }
            break;
        }
        case ActionRequest::RotateLeft45:
            tank.rotateLeft8();
            break;

        case ActionRequest::RotateRight45:
            tank.rotateRight8();
            break;

        case ActionRequest::RotateLeft90:
            tank.rotateLeft4();
            break;

        case ActionRequest::RotateRight90:
            tank.rotateRight4();
            break;

        case ActionRequest::DoNothing:
            break;
        default:
            success = false;
            break;
    }

    recordAction(tank.getPlayerId(), tank.getTankId(), action, success);
    tank.tickCooldown();
}

void MyGameManager_206825176_319089256::moveShells() {
    for (Shell& shell : shells) {
        
        shell.advance(board);
        
    }
}
// after a moveing part has moved (shell/tank) and no collisions - update the location on the borad
void MyGameManager_206825176_319089256::updateBoard() {
    // 1. Clear dynamic elements (TANK1, TANK2, SHELL) from the board
    for (int y = 0; y < board.getHeight(); ++y) {
        for (int x = 0; x < board.getWidth(); ++x) {
            Position pos(x, y);
            Tile& tile = board.getTile(pos);

            // Don't clear walls or mines
            if (tile.getType() == TileType::TANK1 ||
                tile.getType() == TileType::TANK2) {
                tile.setType(TileType::EMPTY);
            }
        }
    }

    // 2. Place alive tanks on the board
    for (const Tank& tank : player1Tanks) {
        if (tank.isAlive()) {
            board.getTile(tank.getPosition()).setType(TileType::TANK1);
        }
    }

    for (const Tank& tank : player2Tanks) {
        if (tank.isAlive()) {
            board.getTile(tank.getPosition()).setType(TileType::TANK2);
        }
    }

}

void MyGameManager_206825176_319089256::checkCollisions() {
    std::vector<size_t> shellsToRemove;

    // === 1. Shell collisions ===
    for (size_t i = 0; i < shells.size(); ++i) {
        Shell& shell1 = shells[i];
        Position pos1 = shell1.getPosition();
        Tile& currTile = board.getTile(pos1);
        // 1.1 Shell–shell
        for (size_t j = i + 1; j < shells.size(); ++j) {
            if (shells[j].getPosition() == pos1) {
                shellsToRemove.push_back(i);
                shellsToRemove.push_back(j);

                goto next_shell;
            }
        }

        // 1.2 Shell–wall
        if (currTile.isWall()) {
            currTile.hitWall();
            shellsToRemove.push_back(i);
            continue;
        }

        // 1.3 Shell–tank1
        if (currTile.isTank1()) {
            for (Tank& tank : player1Tanks) {
                if (tank.isAlive() && tank.getPosition() == pos1) {
                    tank.destroy();
                    currTile.setType(TileType::EMPTY);
                    shellsToRemove.push_back(i);
                    goto next_shell;
                }
            }
        }

        // 1.4 Shell–tank2
        if (currTile.isTank2()) {
            for (Tank& tank : player2Tanks) {
                if (tank.isAlive() && tank.getPosition() == pos1) {
                    tank.destroy();
                    currTile.setType(TileType::EMPTY);
                    shellsToRemove.push_back(i);
                    goto next_shell;
                }
            }
        }

    next_shell:
        continue;
    }

    // === 2. Tank–object collisions ===
    auto checkTankCollision = [&](Tank& tank, std::vector<Tank>& enemyTanks) {
        if (!tank.isAlive()) return;

        Position pos = tank.getPosition();
        Tile& tile = board.getTile(pos);

        // 2.1 Tank on wall – revert move
        if (tile.isWall()) {
            tank.cancelMove();
            return;
        }

        // 2.2 Tank on mine – destroy
        if (tile.isMine()) {
            tank.destroy();
            tile.setType(TileType::EMPTY);
            return;
        }

        // 2.3 Tank on shell – destroy
        for (Shell& shell : shells) {
            if (shell.getPosition() == pos) {
                tank.destroy();
                tile.setType(TileType::EMPTY);
                break;
            }
        }

        // 2.4 Tank collides with enemy tank – destroy both
        for (Tank& enemy : enemyTanks) {
            if (enemy.isAlive() && enemy.getPosition() == pos) {
                tank.destroy();
                enemy.destroy();
                tile.setType(TileType::EMPTY);
                break;
            }
        }
    };

    for (Tank& t1 : player1Tanks) checkTankCollision(t1, player2Tanks);
    for (Tank& t2 : player2Tanks) checkTankCollision(t2, player1Tanks);

    // === 3. Remove dead shells ===
    std::sort(shellsToRemove.begin(), shellsToRemove.end());
    shellsToRemove.erase(std::unique(shellsToRemove.begin(), shellsToRemove.end()), shellsToRemove.end());

    for (auto it = shellsToRemove.rbegin(); it != shellsToRemove.rend(); ++it) {
        shells.erase(shells.begin() + *it);
    }
}

void MyGameManager_206825176_319089256::recordAction(int playerId, int tankId, ActionRequest action, bool success) {
    std::string logEntry = "P" + std::to_string(playerId) + "-T" + std::to_string(tankId) +
                           ": " + std::string(to_string(action)) +
                           (success ? "" : " (BAD STEP)");
    log.push_back(logEntry);
}

std::string MyGameManager_206825176_319089256::getResultMessage() const {
    return resultMessage;
}

void MyGameManager_206825176_319089256::printBoard() const {
    auto boardLines = board.toString();

    for (const Shell& shell : shells) {
        Position p = shell.getPosition();
        if (p.y >= 0 && p.y < board.getHeight() && p.x >= 0 && p.x < board.getWidth()) {
            boardLines[p.y][p.x] = '*';
        }
    }

    for (const std::string& line : boardLines) {
        std::cout << line << "\n";
    }
}
