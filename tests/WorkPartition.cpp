#include "WorkPartition.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace
{
void checkPartition(std::size_t items, std::size_t workers)
{
  const auto check = [=](bool passed)
  {
    if (!passed)
    {
      std::fprintf(stderr, "Partition failed for %zu items, %zu workers\n",
                   items, workers);
      std::exit(EXIT_FAILURE);
    }
  };

  const WorkPartition partition(items, workers);
  check(partition.size() == std::min(items, workers ? workers : 1));
  std::size_t next = 0, id = 0;
  const auto visit = [&](WorkRange range)
  {
    check(id < partition.size());
    check(range.first == next && range.count > 0 &&
          range.count <= items - next);
    check(range.first == partition[id].first &&
          range.count == partition[id].count);
    check(range.count <= partition[0].count &&
          partition[0].count - range.count <= 1);
    if (id > 0)
      check(partition[id - 1].count >= range.count);
    next += range.count;
    ++id;
  };
  SerialExecutor(workers).run(items, visit);
  check(next == items && id == partition.size());
  check(partition[id].first == items && partition[id].count == 0);
}
} // namespace

int main()
{
  for (std::size_t items = 0; items <= 129; ++items)
    for (std::size_t workers = 0; workers <= 32; ++workers)
      checkPartition(items, workers);

  constexpr auto limit = std::numeric_limits<std::size_t>::max();
  checkPartition(limit, 0);
  checkPartition(limit, 8);
  checkPartition(3, limit);
}
