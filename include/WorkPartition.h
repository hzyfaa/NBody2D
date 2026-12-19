#ifndef WORK_PARTITION_H
#define WORK_PARTITION_H

#include <algorithm>
#include <cstddef>
#include <functional>

struct WorkRange
{
  std::size_t first, count;
};

class WorkPartition
{
  std::size_t items, workers;

public:
  // A missing worker count falls back to one serial range.
  constexpr WorkPartition(std::size_t t_items, std::size_t t_workers)
      : items(t_items), workers(t_workers == 0 ? 1 : t_workers)
  {
  }

  [[nodiscard]] constexpr std::size_t size() const
  {
    return std::min(items, workers);
  }

  [[nodiscard]] constexpr WorkRange operator[](std::size_t id) const
  {
    if (id >= size())
      return {items, 0};

    // Give the remainder to the first ranges without multiplying items by id.
    const auto width = items / workers;
    const auto extra = items % workers;
    return {id * width + std::min(id, extra), width + (id < extra)};
  }
};

class WorkExecutor
{
public:
  using Task = std::function<void(WorkRange)>;

  virtual ~WorkExecutor() = default;

  // Cover [0, items) exactly once. All tasks must finish before returning,
  // including on failure. No task may depend on another range's order.
  virtual void run(std::size_t items, const Task &task) const = 0;

  // Each group already represents a batch of work. Skip per-target cutoffs.
  virtual void runGroups(std::size_t groups, const Task &task) const
  {
    run(groups, task);
  }
};

class SerialExecutor final : public WorkExecutor
{
  std::size_t workers;

public:
  explicit SerialExecutor(std::size_t t_workers = 1) : workers(t_workers) {}

  void run(std::size_t items, const Task &task) const override
  {
    const WorkPartition partition(items, workers);
    for (std::size_t i = 0; i < partition.size(); ++i)
      task(partition[i]);
  }
};

#endif
