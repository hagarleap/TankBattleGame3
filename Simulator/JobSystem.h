#pragma once
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <queue>
#include <thread>
#include <vector>

class JobSystem {
public:
  using Job = std::function<void()>;

  explicit JobSystem(size_t num_workers);
  ~JobSystem();

  void enqueue(Job j);
  void waitIdle(); // wait for all work to drain

private:
  void run();

  bool inline_ = false;  
  std::vector<std::thread> workers_;
  std::queue<Job> q_;
  std::mutex m_;
  std::condition_variable cv_, drained_;
  bool stop_ = false;
  size_t inflight_ = 0;
};
