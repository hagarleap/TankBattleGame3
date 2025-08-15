#include "JobSystem.h"

JobSystem::JobSystem(size_t n) {
  if (n == 0) {                         // <— allow zero: inline mode
    inline_ = true;
    return;                             // no workers
  }
  // old behavior for n >= 1
  workers_.reserve(n);
  for (size_t i=0;i<n;i++) workers_.emplace_back([this]{ run(); });
}

JobSystem::~JobSystem() {
  if (inline_) return;                  // no threads to join
  {
    std::lock_guard<std::mutex> lk(m_);
    stop_ = true;
  }
  cv_.notify_all();
  for (auto& t : workers_) t.join();
}

void JobSystem::enqueue(Job j) {
  if (inline_) { j(); return; }         // <— run immediately on caller thread
  {
    std::lock_guard<std::mutex> lk(m_);
    q_.push(std::move(j));
  }
  cv_.notify_one();
}

void JobSystem::waitIdle() {
  if (inline_) return;                  // nothing async to wait for
  std::unique_lock<std::mutex> lk(m_);
  drained_.wait(lk, [this]{ return q_.empty() && inflight_==0; });
}

void JobSystem::run() {
  for(;;) {
    Job job;
    {
      std::unique_lock<std::mutex> lk(m_);
      cv_.wait(lk, [this]{ return stop_ || !q_.empty(); });
      if (stop_ && q_.empty()) return;
      job = std::move(q_.front()); q_.pop();
      ++inflight_;
    }
    job();
    {
      std::lock_guard<std::mutex> lk(m_);
      --inflight_;
      if (q_.empty() && inflight_==0) drained_.notify_all();
    }
  }
}
