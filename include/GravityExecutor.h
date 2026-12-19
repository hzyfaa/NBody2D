#ifndef GRAVITY_EXECUTOR_H
#define GRAVITY_EXECUTOR_H

#include "WorkPartition.h"

#include <cstddef>
#include <memory>
#include <mutex>
#include <vector>

class GravityExecutor final : public WorkExecutor
{
  struct Worker;
  std::vector<std::unique_ptr<Worker>> helpers;
  std::size_t minimum_targets;
  mutable std::mutex dispatch;

public:
  // The caller owns the first range and counts as one worker.
  GravityExecutor();
  explicit GravityExecutor(std::size_t t_workers,
                           std::size_t t_minimum_targets = 320);
  ~GravityExecutor() override;

  void run(std::size_t items, const Task &task) const override;
};

#endif
