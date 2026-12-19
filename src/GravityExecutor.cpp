#include "GravityExecutor.h"

#include <algorithm>
#include <exception>
#include <semaphore>
#include <system_error>
#include <thread>
#include <utility>

namespace
{
std::exception_ptr runRange(const WorkExecutor::Task &task, WorkRange range)
{
  try
  {
    task(range);
    return nullptr;
  }
  catch (...)
  {
    return std::current_exception();
  }
}
} // namespace

struct GravityExecutor::Worker
{
  std::binary_semaphore ready{0}, done{0};
  const Task *task = nullptr;
  WorkRange range{};
  std::exception_ptr failure;
  std::thread thread;

  Worker() : thread([this] { loop(); }) {}

  ~Worker()
  {
    task = nullptr;
    ready.release();
    thread.join();
  }

  void loop()
  {
    while (true)
    {
      ready.acquire();
      if (!task)
        return;
      failure = runRange(*task, range);
      done.release();
    }
  }
};

GravityExecutor::GravityExecutor()
    : GravityExecutor(std::min(8u, std::thread::hardware_concurrency()))
{
}

GravityExecutor::GravityExecutor(std::size_t t_workers,
                                 std::size_t t_minimum_targets)
    : minimum_targets(t_minimum_targets)
{
  for (std::size_t i = 1; i < t_workers; ++i)
  {
    try
    {
      helpers.push_back(std::make_unique<Worker>());
    }
    catch (const std::system_error &)
    {
      // Keep the ranges balanced across the threads we could start.
      break;
    }
  }
}

GravityExecutor::~GravityExecutor() = default;

void GravityExecutor::run(std::size_t items, const Task &task) const
{
  if (items < minimum_targets || items < 2 || helpers.empty())
    return SerialExecutor{}.run(items, task);

  const std::lock_guard lock(dispatch);
  const WorkPartition partition(items, helpers.size() + 1);
  for (std::size_t i = 1; i < partition.size(); ++i)
  {
    Worker &worker = *helpers[i - 1];
    worker.range = partition[i];
    worker.task = &task;
    worker.ready.release();
  }

  auto failure = runRange(task, partition[0]);

  // The task borrows the tree and targets until every range finishes.
  for (std::size_t i = 1; i < partition.size(); ++i)
  {
    Worker &worker = *helpers[i - 1];
    worker.done.acquire();
    auto error = std::exchange(worker.failure, nullptr);
    if (!failure)
      failure = error;
  }
  if (failure)
    std::rethrow_exception(failure);
}
