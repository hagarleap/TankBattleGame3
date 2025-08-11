// Implements the constructors declared in common/*Registration.h
#include "Registry.h"
#include "../common/PlayerRegistration.h"
#include "../common/TankAlgorithmRegistration.h"
#include "../common/GameManagerRegistration.h"

PlayerRegistration::PlayerRegistration(PlayerFactory f) {
  Registry::instance().addPlayer(std::move(f));
}
TankAlgorithmRegistration::TankAlgorithmRegistration(TankAlgorithmFactory f) {
  Registry::instance().addAlgo(std::move(f));
}
GameManagerRegistration::GameManagerRegistration(GameManagerFactory f) {
  Registry::instance().addGM(std::move(f));
}
