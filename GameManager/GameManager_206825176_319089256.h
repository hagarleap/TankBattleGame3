#ifndef GAMEMANAGER_H
#define GAMEMANAGER_H


#include "UserCommon/Board.h"
#include "UserCommon/Tank.h"
#include "UserCommon/Shell.h"
#include "common/ActionRequest.h"
#include "common/Player.h"
#include "common/TankAlgorithm.h"
#include "common/GameResult.h"
#include "common/SatelliteView.h"
#include <vector>
#include <string>
#include <fstream>
#include <memory>
#include "common/AbstractGameManager.h"

namespace GameManager_206825176_319089256 {

    using namespace UserCommon_206825176_319089256;

    class GameManager_206825176_319089256 : public AbstractGameManager {
    public:
        explicit GameManager_206825176_319089256(bool verbose = false);

        GameResult run(
            size_t map_width, size_t map_height,
            const ::SatelliteView& map,
            std::string map_name,
            size_t max_steps, size_t num_shells,
            ::Player& player1, std::string name1,
            ::Player& player2, std::string name2,
            ::TankAlgorithmFactory player1_tank_algo_factory,
            ::TankAlgorithmFactory player2_tank_algo_factory) override;


    private:
        void initFromSatellite(const ::SatelliteView& map, size_t width, size_t height, size_t num_shells);
        size_t runLoop(const std::string& outputFile, GameResult& out);
        std::string getResultMessage() const;
        bool readBoard(const std::string& filename);

        Board board;
        ::Player* player1 = nullptr;
        ::Player* player2 = nullptr;
        std::vector<std::unique_ptr<TankAlgorithm>> tankAlgos1;
        std::vector<std::unique_ptr<TankAlgorithm>> tankAlgos2;
        std::vector<Tank> player1Tanks;
        std::vector<Tank> player2Tanks;
        std::vector<Shell> shells;
        bool verbose = false;
        int stepCounter = 0;
        size_t maxSteps = 1000;
        std::vector<std::string> log;
        bool gameOver = false;
        std::string resultMessage;
        size_t runLoop(const std::string& outputFile, GameResult& out);  // returns rounds


        void tick(const std::vector<ActionRequest>& actions1, const std::vector<ActionRequest>& actions2);
        void handleActionRequest(Tank& tank, ActionRequest& action);
        void moveShells();
        void checkCollisions();
        void updateBoard();
        void recordAction(int playerId, int tankId, ActionRequest action, bool success);
        void printBoard() const;

    };
} // namespace GameManager_206825176_319089256

#endif // GAMEMANAGER_H


