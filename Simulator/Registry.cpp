#include "Registry.h"

Registry& Registry::instance() {
  static Registry inst;
  return inst;
}

void Registry::addPlayer(PlayerFactory f) {
  std::lock_guard<std::mutex> lk(m_);
  allPlayers.push_back(std::move(f));
}
void Registry::addAlgo(TankAlgorithmFactory f) {
  std::lock_guard<std::mutex> lk(m_);
  allAlgos.push_back(std::move(f));
}
void Registry::addGM(GameManagerFactory f) {
  std::lock_guard<std::mutex> lk(m_);
  allGMs.push_back(std::move(f));
}

Registry::Counts Registry::getCounts() const {
  std::lock_guard<std::mutex> lk(m_);
  return Counts{ allPlayers.size(), allAlgos.size(), allGMs.size() };
}

RegisteredSet Registry::sliceNew(const Counts& before, const std::string& label) {
  std::lock_guard<std::mutex> lk(m_);
  RegisteredSet rs;
  rs.label = label;
  for (size_t i = before.players; i < allPlayers.size(); ++i) rs.players.push_back(allPlayers[i]);
  for (size_t i = before.algos;   i < allAlgos.size();   ++i) rs.algos.push_back(allAlgos[i]);
  for (size_t i = before.gms;     i < allGMs.size();     ++i) rs.gms.push_back(allGMs[i]);
  return rs;
}
