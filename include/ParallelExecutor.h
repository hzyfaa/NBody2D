#ifndef PARALLEL_EXECUTOR_H
#define PARALLEL_EXECUTOR_H

#include "WorkPartition.h"

#include <cstddef>
#include <memory>
#include <mutex>
#include <vector>

class ParallelExecutor final : public WorkExecutor
{
  struct Worker;
  std::vector<std::unique_ptr<Worker>> helpers;
  std::size_t minimum_targets;
  mutable std::mutex dispatch;

public:
  // The caller owns the first range and counts as one worker.
  ParallelExecutor();
  explicit ParallelExecutor(std::size_t t_workers,
                            std::size_t t_minimum_targets = 320);
  ~ParallelExecutor() override;

  void run(std::size_t items, const Task &task) const override;
  void runGroups(std::size_t items, const Task &task) const override;
};

#endif
