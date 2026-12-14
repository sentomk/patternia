#pragma once

// Literal value patterns: the public `eq<>` and the deprecated
// `lit_ci()`. `lit()` and `val<>` stay as the implementation of `eq`
// and are no longer exported from `ptn`.
//
// This file provides factory functions to create patterns that match
// against specific literal values. It includes both public API and
// internal implementation details, keeping the module
// self-contained.

#include <functional>
#include <string_view>
#include <type_traits>
#include <utility>

#include "ptn/core/common/diagnostics.hpp"
#include "ptn/pattern/base/fwd.h"

namespace ptn::detail::pat {

  // --- Internal Implementation Details ---

  namespace detail {

    // Selects internal storage type for value-like runtime patterns.
    template <typename V>
    using literal_store_t = std::conditional_t<
        std::is_array_v<std::remove_reference_t<V>>
            || std::is_same_v<std::decay_t<V>, const char *>,
        std::string_view,
        std::decay_t<V>>;

    template <auto V>
    struct static_literal_value_traits {
      using store_t = std::decay_t<decltype(V)>;

      inline static constexpr store_t value = V;
    };

    // Case-insensitive ASCII comparator for string-like values.
    //
    // Performs ASCII-only case folding (`A-Z` -> `a-z`) and compares
    // characters one-by-one.
    struct iequal_ascii {
      static constexpr char tolower_ascii(char c) {
        return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c;
      }

      constexpr bool operator()(std::string_view a,
                                std::string_view b) const noexcept {
        if (a.size() != b.size()) {
          return false;
        }
        for (std::size_t i = 0; i < a.size(); ++i) {
          if (tolower_ascii(a[i]) != tolower_ascii(b[i])) {
            return false;
          }
        }
        return true;
      }

      template <typename A,
                typename B,
                typename = std::enable_if_t<
                    std::is_convertible_v<A, std::string_view>
                    && std::is_convertible_v<B, std::string_view>>>
      constexpr bool operator()(A const &a,
                                B const &b) const noexcept {
        return (*this)(std::string_view(a), std::string_view(b));
      }
    };

    // A pattern that matches a subject by comparing it with a stored
    // value.
    template <typename V, typename Cmp = std::equal_to<>>
    struct literal_pattern
        : base::pattern_base<literal_pattern<V, Cmp>> {
      using store_t = detail::literal_store_t<V>;

      store_t v;

#if defined(__cpp_no_unique_address)                                \
    && __cpp_no_unique_address >= 201803L
      [[no_unique_address]] Cmp cmp{};
#else
      Cmp cmp{};
#endif

      constexpr literal_pattern(store_t val, Cmp c = {})
          : v(std::move(val)), cmp(std::move(c)) {
      }

      template <typename X>
      constexpr bool match(X const &x) const
          noexcept(noexcept(cmp(x, v))) {
        return cmp(x, v);
      }

      template <typename X>
      constexpr auto bind(const X & /*subj*/) const {
        return std::tuple<>{};
      }
    };

    // A literal pattern whose matched value is encoded in the type.
    template <auto V, typename Cmp = std::equal_to<>>
    struct static_literal_pattern
        : base::pattern_base<static_literal_pattern<V, Cmp>> {
      using value_traits = static_literal_value_traits<V>;
      using store_t      = typename value_traits::store_t;

      inline static constexpr store_t value = value_traits::value;

#if defined(__cpp_no_unique_address)                                \
    && __cpp_no_unique_address >= 201803L
      [[no_unique_address]] Cmp cmp{};
#else
      Cmp cmp{};
#endif

      constexpr explicit static_literal_pattern(Cmp c = {})
          : cmp(std::move(c)) {
      }

      // `eq<V>()` has no subpattern and is `eq<V>` itself;
      // `eq<V>(p)` also matches the value against p (defined in
      // eq.hpp).
      constexpr static_literal_pattern operator()() const {
        return *this;
      }

      template <typename P>
      constexpr auto operator()(P &&p) const;

      template <typename X>
      constexpr bool match(X const &x) const
          noexcept(noexcept(cmp(x, value))) {
        return cmp(x, value);
      }

      template <typename X>
      constexpr auto bind(const X & /*subj*/) const {
        return std::tuple<>{};
      }
    };

  } // namespace detail

  // --- Public API ---

  template <typename V>
  constexpr auto lit(V &&v) {
    using store_t = detail::literal_store_t<V>;
    core::common::static_assert_literal_store_type<store_t>();

    return detail::literal_pattern<store_t>(
        store_t(std::forward<V>(v)));
  }

  template <auto V>
  inline constexpr auto val = [] {
    using store_t = typename detail::static_literal_value_traits<
        V>::store_t;
    core::common::static_assert_literal_store_type<store_t>();
    return detail::static_literal_pattern<V>{};
  }();

  namespace detail {

    // The default argument of `eq<>`: the address of an object no
    // user can name, so `eq<V>` with a user value never selects the
    // run-time form.
    inline constexpr char eq_runtime_tag = 0;

    template <typename>
    inline constexpr bool eq_dependent_false = false;

    // `eq<>`: no compile-time value, so its parentheses hold the
    // subpattern the value must match. A value that is not a pattern
    // is compared for equality, as anywhere a subpattern goes, and
    // gives the same pattern as `lit(x)` (defined in eq.hpp).
    struct eq_runtime {
      template <typename P>
      constexpr auto operator()(P &&p) const;

      template <typename T = void>
      constexpr auto operator()() const {
        static_assert(
            eq_dependent_false<T>,
            "[Patternia.eq]: eq<>() has neither a value nor "
            "a subpattern. Write eq<1> for a constant or "
            "eq<>(x) for a value known at run time.");
      }

      // The deduced return type makes the body, and so the
      // assertion, instantiate at the use; MSVC defers a body with a
      // declared return type and reports the later errors instead.
      template <typename Handler>
      friend constexpr auto operator>>(eq_runtime, Handler &&) {
        static_assert(eq_dependent_false<Handler>,
                      "[Patternia.eq]: eq<> has no value to compare "
                      "with. Pass it at run time, e.g. eq<>(x) >> "
                      "handler, or as a constant, e.g. eq<1> >> "
                      "handler.");
      }
    };

    template <auto V>
    constexpr auto make_eq() {
      if constexpr (std::is_same_v<decltype(V), const char *>) {
        if constexpr (V == &eq_runtime_tag) {
          return eq_runtime{};
        }
        else {
          return val<V>;
        }
      }
      else {
        return val<V>;
      }
    }

  } // namespace detail

  // `eq<V>` matches a value equal to the constant V and is the same
  // pattern as `val<V>`. The parentheses hold a subpattern, as for
  // `is<T>(p)`: `eq<>(x)` matches a value equal to x, known at run
  // time, and is the same pattern as `lit(x)`; `eq<V>(p)` requires
  // both.
  //
  // The C++17 declaration sits in its own inline namespace so that a
  // later declaration for C++20 translation units, which also takes
  // string and class-type constants, is a different entity.
  inline namespace cxx17 {
    template <auto V = &detail::eq_runtime_tag>
    inline constexpr auto eq = detail::make_eq<V>();
  } // namespace cxx17

  // Deprecated, removed in v1.0: ASCII-only case folding is a domain
  // choice that a guard such as `_[f]` lets the caller make
  // explicitly.
  template <typename V>
  [[deprecated("[Patternia.lit_ci]: deprecated, removed in v1.0. "
               "Use a guard with your own comparison instead, "
               "e.g. _[is_hello] with is_hello(std::string_view).")]]
  constexpr auto lit_ci(V &&v) {
    using store_t = detail::literal_store_t<V>;
    core::common::static_assert_literal_store_type<store_t>();

    return detail::literal_pattern<store_t, detail::iequal_ascii>(
        store_t(std::forward<V>(v)), detail::iequal_ascii{});
  }

} // namespace ptn::detail::pat

// --- Binding Contract Declaration ---

namespace ptn::detail::pat::base {

  template <typename V, typename Cmp, typename Subject>
  struct default_binding_args<pat::detail::literal_pattern<V, Cmp>,
                              Subject> {
    using type = std::tuple<>;
  };

  template <auto V, typename Cmp, typename Subject>
  struct default_binding_args<
      pat::detail::static_literal_pattern<V, Cmp>,
      Subject> {
    using type = std::tuple<>;
  };

} // namespace ptn::detail::pat::base
