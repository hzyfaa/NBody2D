#include "ParallelExecutor.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <latch>
#include <set>
#include <thread>

namespace
{
void check(bool passed, const char *message)
{
  if (!passed)
  {
    std::fprintf(stderr, "%s\n", message);
    std::exit(EXIT_FAILURE);
  }
}

void checkRanges(const ParallelExecutor &executor, std::size_t items,
                 std::size_t workers)
{
  const WorkPartition expected(items, workers);
  std::atomic<unsigned> seen{0};
  executor.run(items,
               [&](WorkRange range)
               {
                 for (std::size_t i = 0; i < expected.size(); ++i)
                 {
                   if (range.first != expected[i].first)
                     continue;
                   check(range.count == expected[i].count, "Wrong range size");
                   const auto bit = 1u << i;
                   check(!(seen.fetch_or(bit) & bit), "Repeated range");
                   return;
                 }
                 check(false, "Unexpected range");
               });
  check(seen == (1u << expected.size()) - 1, "Missing range");
}

void checkWorkers(const ParallelExecutor &executor)
{
  std::array<std::thread::id, 4> ids;
  for (int repeat = 0; repeat < 3; ++repeat)
  {
    std::latch started(4);
    const auto arrive = [&](WorkRange range)
    {
      const auto worker = range.first / range.count;
      const auto id = std::this_thread::get_id();
      if (repeat)
        check(ids[worker] == id, "Worker was replaced");
      ids[worker] = id;
      started.arrive_and_wait();
    };
    if (repeat == 1)
      executor.runGroups(4, arrive);
    else
      executor.run(320, arrive);
    check(ids[0] == std::this_thread::get_id(), "Caller did not participate");
    check(std::set(ids.begin(), ids.end()).size() == 4,
          "Expected four threads");
  }
}

void checkFailure(const ParallelExecutor &executor, std::size_t failing)
{
  std::atomic<int> finished{0};
  try
  {
    executor.run(4,
                 [&](WorkRange range)
                 {
                   if (range.first == failing)
                     throw failing;
                   ++finished;
                 });
    check(false, "Lost task exception");
  }
  catch (std::size_t id)
  {
    check(id == failing && finished == 3, "Incomplete batch on failure");
  }
  checkRanges(executor, 17, 4);
}
} // namespace

int main()
{
  checkRanges(ParallelExecutor(0, 0), 11, 1);
  checkRanges(ParallelExecutor(1, 0), 11, 1);
  const ParallelExecutor gated(4);
  checkRanges(gated, 319, 1);
  checkRanges(gated, 320, 4);
  checkWorkers(gated);

  const ParallelExecutor executor(4, 0);
  checkWorkers(executor);
  checkFailure(executor, 0);
  checkFailure(executor, 2);
  for (std::size_t items = 0; items < 256; ++items)
    checkRanges(executor, items % 19, 4);
}
