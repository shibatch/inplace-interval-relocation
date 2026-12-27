#include "device.hpp"

#include <array>
#include <iostream>

int main() {
  using namespace relocation_vk;
  Device gpu;
  auto values = gpu.buffer(20);
  const std::array backings{Slice(values)};
  const std::array input{1u, 2u, 3u, 4u, 5u};
  const std::array moves{Move{{0, 0}, {0, 12}, 8}, Move{{0, 8}, {0, 0}, 8}};
  gpu.upload(backings.front(), input.data());
  const auto plan = gpu.plan(moves, backings);
  const auto schedule = plan.choose_execution({});
  auto batch = gpu.record(plan, schedule, backings);
  gpu.execute(batch);
  std::array<std::uint32_t, 5> output{};
  gpu.download(backings.front(), output.data());
  if (output != std::array{3u, 4u, 3u, 1u, 2u})
    return 1;
  for (auto word : output)
    std::cout << word << ' ';
  std::cout << '\n';
}
