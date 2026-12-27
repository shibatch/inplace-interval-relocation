#pragma once

#include <limits>
#include <optional>
#include <stdexcept>
#include <type_traits>

namespace relocation_vk::checked {

template <typename T>
constexpr std::optional<T> try_add(T a, T b) {
  static_assert(std::is_unsigned_v<T>);
  if (b > std::numeric_limits<T>::max() - a)
    return {};
  return a + b;
}

template <typename T>
constexpr std::optional<T> try_multiply(T a, T b) {
  static_assert(std::is_unsigned_v<T>);
  if (a && b > std::numeric_limits<T>::max() / a)
    return {};
  return a * b;
}

template <typename T>
constexpr std::optional<T> try_ceil_div(T a, T b) {
  static_assert(std::is_unsigned_v<T>);
  if (!b)
    return {};
  return a / b + (a % b != 0);
}

template <typename T>
T add(T a, T b) {
  auto result = try_add(a, b);
  if (!result)
    throw std::overflow_error("relocation address or count overflow");
  return *result;
}

template <typename T>
T multiply(T a, T b) {
  auto result = try_multiply(a, b);
  if (!result)
    throw std::overflow_error("relocation size overflow");
  return *result;
}

} // namespace relocation_vk::checked
