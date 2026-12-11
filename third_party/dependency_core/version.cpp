// Maven nested-item comparison adapted from Apache Maven 3.9.9.
// SPDX-License-Identifier: Apache-2.0. See NOTICE and LICENSE-APACHE-2.0.txt.
#include <algorithm>
#include <array>
#include <cctype>
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "bugg/dependency_version.h"

namespace bugg::dependency {
namespace {
enum class Kind { Number, String, List };
struct Item {
  Kind kind;
  std::string value;
  std::vector<const Item *> children;
};
std::string trim(std::string_view value) {
  auto first = value.find_first_not_of(" \t\r\n");
  if (first == value.npos) return {};
  return std::string(value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1));
}
bool valid(std::string_view value) {
  return !value.empty() && std::none_of(value.begin(), value.end(), [](unsigned char c) {
    return c <= 32 || c >= 127 || c == '[' || c == ']' || c == '(' || c == ')' || c == ',' ||
           c == '$' || c == '{' || c == '}';
  });
}
int compare_text(std::string_view left, std::string_view right) {
  const auto result = left.compare(right);
  return (result > 0) - (result < 0);
}
std::string qualifier(const std::string &value) {
  constexpr std::array<std::string_view, 7> names{"alpha",    "beta", "milestone", "rc",
                                                  "snapshot", "",     "sp"};
  auto found = std::find(names.begin(), names.end(), value);
  return found == names.end() ? "7-" + value : std::to_string(found - names.begin());
}
int compare(const Item *left, const Item *right) {
  std::vector<std::pair<const Item *, const Item *>> pending{{left, right}};
  while (!pending.empty()) {
    auto [l, r] = pending.back();
    pending.pop_back();
    if (!l && !r) continue;
    int sign = 1, result = 0;
    if (!l) {
      std::swap(l, r);
      sign = -1;
    }
    if (!r && l->kind == Kind::Number) {
      result = l->value != "0";
    } else if (!r && l->kind == Kind::String) {
      result = compare_text(qualifier(l->value), "5");
    } else if (r && l->kind != r->kind) {
      result =
          l->kind == Kind::Number || (l->kind == Kind::List && r->kind == Kind::String) ? 1 : -1;
    } else if (l->kind == Kind::Number) {
      result = l->value.size() == r->value.size()  ? compare_text(l->value, r->value)
               : l->value.size() > r->value.size() ? 1
                                                   : -1;
    } else if (l->kind == Kind::String) {
      result = compare_text(qualifier(l->value), qualifier(r->value));
    } else {
      const auto r_size = r ? r->children.size() : 0;
      for (auto i = std::max(l->children.size(), r_size); i > 0; --i) {
        const auto *lc = i <= l->children.size() ? l->children[i - 1] : nullptr;
        const auto *rc = i <= r_size ? r->children[i - 1] : nullptr;
        if (sign < 0)
          pending.emplace_back(rc, lc);
        else
          pending.emplace_back(lc, rc);
      }
    }
    if (result) return sign * result;
  }
  return 0;
}
Item item(bool digit, std::string value, bool followed = false) {
  if (digit) {
    auto first = value.find_first_not_of('0');
    value = first == value.npos ? "0" : value.substr(first);
  } else {
    if (followed && value.size() == 1) {
      if (value == "a") value = "alpha";
      if (value == "b") value = "beta";
      if (value == "m") value = "milestone";
    }
    if (value == "ga" || value == "final" || value == "release") value.clear();
    if (value == "cr") value = "rc";
  }
  return {digit ? Kind::Number : Kind::String, std::move(value), {}};
}
std::optional<std::deque<Item>> parse(std::string_view input) {
  if (!valid(input)) return {};
  std::string value(input);
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  std::deque<Item> nodes{{Kind::List, {}, {}}};
  Item *list = &nodes.front();
  std::vector<Item *> stack{list};
  const auto append = [&](Item child) {
    list->children.push_back(&nodes.emplace_back(std::move(child)));
  };
  const auto nest = [&] {
    append({Kind::List, {}, {}});
    list = &nodes.back();
    stack.push_back(list);
  };
  bool digit = false;
  size_t start = 0;
  for (size_t i = 0; i < value.size(); ++i) {
    const auto c = value[i];
    if (c == '.' || c == '-') {
      append(i == start ? item(true, "0") : item(digit, value.substr(start, i - start)));
      start = i + 1;
      if (c == '-') nest();
    } else if (c >= '0' && c <= '9') {
      if (!digit && i > start) {
        if (!list->children.empty()) nest();
        append(item(false, value.substr(start, i - start), true));
        start = i;
        nest();
      }
      digit = true;
    } else {
      if (digit && i > start) {
        append(item(true, value.substr(start, i - start)));
        start = i;
        nest();
      }
      digit = false;
    }
  }
  if (value.size() > start) {
    if (!digit && !list->children.empty()) nest();
    append(item(digit, value.substr(start)));
  }
  for (auto current = stack.rbegin(); current != stack.rend(); ++current) {
    auto &children = (*current)->children;
    for (size_t index = children.size(); index > 0;) {
      --index;
      const auto *child = children[index];
      const bool empty = child->kind == Kind::List     ? child->children.empty()
                         : child->kind == Kind::Number ? child->value == "0"
                                                       : qualifier(child->value) == "5";
      // Preserve interior zero components (60.0.4 is not 60.4); only
      // trailing numeric zeros are Maven-insignificant.
      const bool trailing_zero = child->kind == Kind::Number && child->value == "0" &&
                                 index + 1 == children.size();
      if (empty && (trailing_zero || child->kind != Kind::Number))
        children.erase(children.begin() + index);
      else if (child->kind != Kind::List)
        break;
    }
  }
  return nodes;
}
}  // namespace
std::optional<int> compare_maven(std::string_view left, std::string_view right) {
  auto l = parse(left), r = parse(right);
  if (!l || !r) return {};
  return compare(&l->front(), &r->front());
}
std::optional<bool> matches_maven(std::string_view version, std::string_view expression) {
  auto candidate = parse(version);
  if (!candidate) return {};
  auto remaining = trim(expression);
  if (remaining.empty() || remaining == "*") return true;
  if (remaining.find_first_of("<>~^=") != remaining.npos) return {};
  // A bare Maven version is a recommendation with an unrestricted range;
  // exact constraints are written [version]. Do not interpret it as equality.
  if (remaining.front() != '[' && remaining.front() != '(')
    return parse(remaining) ? std::optional(true) : std::nullopt;
  bool result = false;
  while (!remaining.empty()) {
    if (remaining.front() != '[' && remaining.front() != '(') return {};
    const auto close = remaining.find_first_of(")]");
    if (close == remaining.npos) return {};
    const bool lower_inclusive = remaining.front() == '[';
    const bool upper_inclusive = remaining[close] == ']';
    const auto bounds = remaining.substr(1, close - 1);
    const auto comma = bounds.find(',');
    if (comma == bounds.npos) {
      if (!lower_inclusive || !upper_inclusive) return {};
      auto exact = parse(trim(bounds));
      if (!exact) return {};
      result |= compare(&candidate->front(), &exact->front()) == 0;
    } else {
      if (bounds.find(',', comma + 1) != bounds.npos) return {};
      auto lower = trim(bounds.substr(0, comma)), upper = trim(bounds.substr(comma + 1));
      auto l = lower.empty() ? std::nullopt : parse(lower);
      auto r = upper.empty() ? std::nullopt : parse(upper);
      // Maven's VersionRange permits an empty endpoint with either bracket;
      // inclusivity has meaning only when that endpoint actually exists.
      if ((!lower.empty() && !l) || (!upper.empty() && !r))
        return {};
      if (l && r) {
        const auto order = compare(&l->front(), &r->front());
        if (order > 0 || (order == 0 && (!lower_inclusive || !upper_inclusive))) return {};
      }
      const auto low = l ? compare(&candidate->front(), &l->front()) : 1;
      const auto high = r ? compare(&candidate->front(), &r->front()) : -1;
      result |=
          (low > 0 || low == 0 && lower_inclusive) && (high < 0 || high == 0 && upper_inclusive);
    }
    remaining = trim(remaining.substr(close + 1));
    if (!remaining.empty()) {
      if (remaining.front() != ',') return {};
      remaining = trim(remaining.substr(1));
      if (remaining.empty()) return {};
    }
  }
  return result;
}
}  // namespace bugg::dependency
