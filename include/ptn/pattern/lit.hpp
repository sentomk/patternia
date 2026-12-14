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
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "ptn/core/common/diagnostics.hpp"
#include "ptn/pattern/base/fwd.h"

// C++20 adds string and class-type constants to `eq<V>`. Clang 19
// supports them but still reports __cpp_nontype_template_args as
// 201411, so the language version decides.
#if __cplusplus >= 202002L                                          \
    || (defined(_MSVC_LANG) && _MSVC_LANG >= 202002L)
#define PTN_DETAIL_CXX20_EQ 1
#else
#define PTN_DETAIL_CXX20_EQ 0
#endif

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

    template <typename T>
    struct is_text_store : std::false_type {};
    template <typename C, typename Traits>
    struct is_text_store<std::basic_string_view<C, Traits>>
        : std::true_type {};
    template <typename C, typename Traits, typename Alloc>
    struct is_text_store<std::basic_string<C, Traits, Alloc>>
        : std::true_type {};
    template <typename T>
    inline constexpr bool is_text_store_v = is_text_store<T>::value;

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
        // A string is compared by length, then by characters, rather
        // than through operator== on two views, which compilers can
        // keep out of line in a long run of cases.
        if constexpr (std::is_same_v<Cmp, std::equal_to<>>
                      && is_text_store_v<store_t>) {
          using view_t = std::basic_string_view<
              typename store_t::value_type,
              typename store_t::traits_type>;
          if constexpr (std::is_convertible_v<const X &, view_t>) {
            const view_t s(x);
            const view_t lit(v);
            return s.size() == lit.size()
                   && view_t::traits_type::compare(
                          s.data(), lit.data(), lit.size())
                          == 0;
          }
          else {
            return cmp(x, v);
          }
        }
        else {
          return cmp(x, v);
        }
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

#if PTN_DETAIL_CXX20_EQ
    // The template argument of `eq<V>` in C++20: any structural
    // constant, or a string literal, stored by value without its
    // terminator so that `eq<"quit">` is a valid template argument.
    template <typename T, std::size_t N = 0>
    struct eq_constant {
      T value;
      constexpr eq_constant(T v) : value(v) {
      }
    };

    template <typename C, std::size_t N>
    struct eq_constant<C[N], N> {
      C chars[N]{};
      constexpr eq_constant(const C (&s)[N]) {
        for (std::size_t i = 0; i < N; ++i)
          chars[i] = s[i];
      }
      constexpr std::basic_string_view<C> view() const {
        return {chars, N - 1};
      }
    };

    template <typename T>
    eq_constant(T) -> eq_constant<T>;
    template <typename C, std::size_t N>
    eq_constant(const C (&)[N]) -> eq_constant<C[N], N>;

    template <typename T>
    struct is_text_constant : std::false_type {};
    template <typename C, std::size_t N>
    struct is_text_constant<eq_constant<C[N], N>> : std::true_type {
    };

    // The default argument of `eq<>`, a type no user names.
    struct eq_runtime_arg {};
    inline constexpr eq_constant<eq_runtime_arg> eq_runtime_tag{
        eq_runtime_arg{}};

    // `eq<"quit">`: equal to a string constant, compared as a
    // `basic_string_view` of the literal's character type.
    template <eq_constant V>
    struct static_text_pattern
        : base::pattern_base<static_text_pattern<V>> {
      using store_t = std::remove_cv_t<decltype(V.view())>;
      // Lets the dispatch planner treat it like a runtime literal.
      static constexpr bool is_text_constant_pattern = true;

      // The length is a constant: compare it first, then the
      // characters over that fixed length. Compilers lower a short
      // literal to a few integer compares this way, where a call to
      // operator== on two string views can stay out of line.
      template <typename X>
      constexpr bool match(const X &x) const {
        if constexpr (std::is_convertible_v<const X &, store_t>) {
          constexpr std::size_t n = V.view().size();
          const store_t         s(x);
          return s.size() == n
                 && store_t::traits_type::compare(
                        s.data(), V.view().data(), n)
                        == 0;
        }
        else {
          return std::equal_to<>{}(x, V.view());
        }
      }

      template <typename X>
      constexpr auto bind(const X &) const {
        return std::tuple<>{};
      }

      constexpr static_text_pattern operator()() const {
        return *this;
      }

      template <typename P>
      constexpr auto operator()(P &&p) const;
    };

    template <eq_constant V>
    constexpr auto make_eq() {
      using arg_t = std::remove_cv_t<decltype(V)>;
      if constexpr (std::is_same_v<arg_t,
                                   eq_constant<eq_runtime_arg>>)
        return eq_runtime{};
      else if constexpr (is_text_constant<arg_t>::value)
        return static_text_pattern<V>{};
      else
        return val<V.value>;
    }
#else
    // The default argument of `eq<>`: the address of an object no
    // user can name, so `eq<V>` with a user value never selects the
    // run-time form.
    inline constexpr char eq_runtime_tag = 0;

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
#endif

  } // namespace detail

  // `eq<V>` matches a value equal to the constant V and is the same
  // pattern as `val<V>`. The parentheses hold a subpattern, as for
  // `is<T>(p)`: `eq<>(x)` matches a value equal to x, known at run
  // time, and is the same pattern as `lit(x)`; `eq<V>(p)` requires
  // both.
  //
  // C++20 also takes string and class-type constants. The two
  // declarations sit in different inline namespaces, so C++17 and
  // C++20 translation units of one program declare different
  // entities.
#if PTN_DETAIL_CXX20_EQ
  inline namespace cxx20 {
    template <detail::eq_constant V = detail::eq_runtime_tag>
    inline constexpr auto eq = detail::make_eq<V>();
  } // namespace cxx20
#else
  inline namespace cxx17 {
    template <auto V = &detail::eq_runtime_tag>
    inline constexpr auto eq = detail::make_eq<V>();
  } // namespace cxx17
#endif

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

#if PTN_DETAIL_CXX20_EQ
  template <pat::detail::eq_constant V, typename Subject>
  struct default_binding_args<pat::detail::static_text_pattern<V>,
                              Subject> {
    using type = std::tuple<>;
  };
#endif

} // namespace ptn::detail::pat::base
