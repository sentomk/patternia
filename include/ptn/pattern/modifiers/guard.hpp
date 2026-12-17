#pragma once

// Guard modifiers and placeholder expressions for pattern matching.
//
// Provides guard functionality that combines patterns with predicate
// conditions. Includes placeholder expressions for comparison
// operations and the guarded_pattern wrapper for applying predicates
// to bound values.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <tuple>
#include <utility>

#include "ptn/pattern/base/fwd.h"
#include "ptn/pattern/base/binding_base.hpp"
#include "ptn/pattern/base/pattern_base.hpp"
#include "ptn/pattern/base/pattern_traits.hpp"
#include "ptn/pattern/modifiers/placeholder.hpp"
#include "ptn/core/common/diagnostics.hpp"

namespace ptn::detail::pat::mod {

  // Binary predicate template for comparison operations.
  template <typename Op, typename RHS>
  struct binary_predicate : traits::guard_predicate_tag {

    RHS rhs;

    template <typename T>
    constexpr bool operator()(T &&v) const
        noexcept(noexcept(Op{}(v, rhs))) {
      return Op{}(v, rhs);
    }
  };

  // Multi-value guard expressions

  // Value wrapper for literals in expression templates.
  template <typename T>
  struct val_t {
    T v;
  };

  // Creates a value wrapper for expression templates.
  template <typename T>
  constexpr auto val(T &&x) {
    return val_t<std::decay_t<T>>{std::forward<T>(x)};
  }

  // Binary expression node for expression templates.
  template <typename Op, typename L, typename R>
  struct bin_expr {
    L l;
    R r;
  };

  // Unary expression node for expression templates.
  template <typename Op, typename X>
  struct un_expr {
    X x;
  };

  // Normalizes operands to expression nodes.
  template <typename T>
  constexpr auto as_expr(T &&x) {
    if constexpr (traits::is_arg_expr_v<T>) {
      return std::forward<T>(x);
    }
    else {
      return val(std::forward<T>(x));
    }
  }

  // Evaluates argument placeholder against bound tuple.
  template <typename Tuple, std::size_t I>
  constexpr decltype(auto) eval(const arg_t<I> &, Tuple &&t) {
    return std::get<I>(std::forward<Tuple>(t));
  }

  // Evaluates value wrapper.
  template <typename Tuple, typename T>
  constexpr decltype(auto) eval(const val_t<T> &v, Tuple &&) {
    return (v.v);
  }

  // Evaluates binary expression.
  //
  // The bound tuple is read through an lvalue on purpose: guard
  // evaluation is read-only, and forwarding the same tuple into
  // both operands would be unsequenced (bugprone-use-after-move).
  template <typename Tuple, typename Op, typename L, typename R>
  constexpr decltype(auto) eval(const bin_expr<Op, L, R> &e,
                                Tuple                   &&t) {
    return std::decay_t<Op>{}(eval(e.l, t), eval(e.r, t));
  }

  // Evaluates unary expression.
  template <typename Tuple, typename Op, typename X>
  constexpr decltype(auto) eval(const un_expr<Op, X> &e, Tuple &&t) {
    return Op{}(eval(e.x, std::forward<Tuple>(t)));
  }

  // Makes expression callable as predicate on bound tuples.
  template <typename Expr>
  struct tuple_predicate : traits::guard_predicate_tag {
    Expr expr;

    constexpr explicit tuple_predicate(Expr e) : expr(std::move(e)) {
    }

    template <typename Tuple>
    constexpr bool operator()(Tuple &&t) const {
      return eval(expr, std::forward<Tuple>(t));
    }
  };

  // Creates a tuple predicate from expression.
  template <typename E>
  constexpr auto make_pred(E &&e) {
    return tuple_predicate<std::decay_t<E>>{
        as_expr(std::forward<E>(e))};
  }

  template <std::size_t I>
  struct max_arg_index<arg_t<I>>
      : std::integral_constant<std::size_t, I> {};

  template <typename T>
  struct max_arg_index<val_t<T>>
      : std::integral_constant<std::size_t, 0> {};

  template <typename Op, typename L, typename R>
  struct max_arg_index<bin_expr<Op, L, R>>
      : std::integral_constant<std::size_t,
                               (max_arg_index<L>::value
                                        > max_arg_index<R>::value
                                    ? max_arg_index<L>::value
                                    : max_arg_index<R>::value)> {};

  template <typename Op, typename X>
  struct max_arg_index<un_expr<Op, X>>
      : std::integral_constant<std::size_t,
                               max_arg_index<X>::value> {};

  template <typename T>
  inline constexpr std::size_t
      max_arg_index_v = max_arg_index<std::decay_t<T>>::value;

  // Modulo operation helper.
  struct mod_op {
    template <typename A, typename B>
    constexpr decltype(auto) operator()(A &&a, B &&b) const {
      return std::forward<A>(a) % std::forward<B>(b);
    }
  };

  // --- operator overloads (arith / cmp / logic / unary) ---

  struct unary_plus_op {
    template <typename T>
    constexpr decltype(auto) operator()(T &&value) const {
      return +std::forward<T>(value);
    }
  };

  template <typename X,
            std::enable_if_t<traits::is_arg_expr_v<X>, int> = 0>
  constexpr auto operator+(X &&x) {
    return un_expr<unary_plus_op,
                   decltype(as_expr(std::forward<X>(x)))>{
        as_expr(std::forward<X>(x))};
  }

  template <typename X,
            std::enable_if_t<traits::is_arg_expr_v<X>, int> = 0>
  constexpr auto operator-(X &&x) {
    return un_expr<std::negate<>,
                   decltype(as_expr(std::forward<X>(x)))>{
        as_expr(std::forward<X>(x))};
  }

  // Arithmetic operators.
  template <typename L,
            typename R,
            std::enable_if_t<(traits::is_arg_expr_v<L>
                              || traits::is_arg_expr_v<R>),
                             int> = 0>
  constexpr auto operator+(L &&l, R &&r) {
    return bin_expr<std::plus<>,
                    decltype(as_expr(std::forward<L>(l))),
                    decltype(as_expr(std::forward<R>(r)))>{
        as_expr(std::forward<L>(l)), as_expr(std::forward<R>(r))};
  }

  template <typename L,
            typename R,
            std::enable_if_t<(traits::is_arg_expr_v<L>
                              || traits::is_arg_expr_v<R>),
                             int> = 0>
  constexpr auto operator-(L &&l, R &&r) {
    return bin_expr<std::minus<>,
                    decltype(as_expr(std::forward<L>(l))),
                    decltype(as_expr(std::forward<R>(r)))>{
        as_expr(std::forward<L>(l)), as_expr(std::forward<R>(r))};
  }

  template <typename L,
            typename R,
            std::enable_if_t<(traits::is_arg_expr_v<L>
                              || traits::is_arg_expr_v<R>),
                             int> = 0>
  constexpr auto operator*(L &&l, R &&r) {
    return bin_expr<std::multiplies<>,
                    decltype(as_expr(std::forward<L>(l))),
                    decltype(as_expr(std::forward<R>(r)))>{
        as_expr(std::forward<L>(l)), as_expr(std::forward<R>(r))};
  }

  template <typename L,
            typename R,
            std::enable_if_t<(traits::is_arg_expr_v<L>
                              || traits::is_arg_expr_v<R>),
                             int> = 0>
  constexpr auto operator/(L &&l, R &&r) {
    return bin_expr<std::divides<>,
                    decltype(as_expr(std::forward<L>(l))),
                    decltype(as_expr(std::forward<R>(r)))>{
        as_expr(std::forward<L>(l)), as_expr(std::forward<R>(r))};
  }

  // Modulo operator.
  template <typename L,
            typename R,
            std::enable_if_t<(traits::is_arg_expr_v<L>
                              || traits::is_arg_expr_v<R>),
                             int> = 0>
  constexpr auto operator%(L &&l, R &&r) {
    return bin_expr<mod_op,
                    decltype(as_expr(std::forward<L>(l))),
                    decltype(as_expr(std::forward<R>(r)))>{
        as_expr(std::forward<L>(l)), as_expr(std::forward<R>(r))};
  }

  // Comparison operators returning tuple predicates
  template <typename L,
            typename R,
            std::enable_if_t<(traits::is_arg_expr_v<L>
                              || traits::is_arg_expr_v<R>),
                             int> = 0>
  constexpr auto operator==(L &&l, R &&r) {
    return make_pred(bin_expr<std::equal_to<>,
                              decltype(as_expr(std::forward<L>(l))),
                              decltype(as_expr(std::forward<R>(r)))>{
        as_expr(std::forward<L>(l)), as_expr(std::forward<R>(r))});
  }

  template <typename L,
            typename R,
            std::enable_if_t<(traits::is_arg_expr_v<L>
                              || traits::is_arg_expr_v<R>),
                             int> = 0>
  constexpr auto operator!=(L &&l, R &&r) {
    return make_pred(bin_expr<std::not_equal_to<>,
                              decltype(as_expr(std::forward<L>(l))),
                              decltype(as_expr(std::forward<R>(r)))>{
        as_expr(std::forward<L>(l)), as_expr(std::forward<R>(r))});
  }

  template <typename L,
            typename R,
            std::enable_if_t<(traits::is_arg_expr_v<L>
                              || traits::is_arg_expr_v<R>),
                             int> = 0>
  constexpr auto operator<(L &&l, R &&r) {
    return make_pred(bin_expr<std::less<>,
                              decltype(as_expr(std::forward<L>(l))),
                              decltype(as_expr(std::forward<R>(r)))>{
        as_expr(std::forward<L>(l)), as_expr(std::forward<R>(r))});
  }

  template <typename L,
            typename R,
            std::enable_if_t<(traits::is_arg_expr_v<L>
                              || traits::is_arg_expr_v<R>),
                             int> = 0>
  constexpr auto operator<=(L &&l, R &&r) {
    return make_pred(bin_expr<std::less_equal<>,
                              decltype(as_expr(std::forward<L>(l))),
                              decltype(as_expr(std::forward<R>(r)))>{
        as_expr(std::forward<L>(l)), as_expr(std::forward<R>(r))});
  }

  template <typename L,
            typename R,
            std::enable_if_t<(traits::is_arg_expr_v<L>
                              || traits::is_arg_expr_v<R>),
                             int> = 0>
  constexpr auto operator>(L &&l, R &&r) {
    return make_pred(bin_expr<std::greater<>,
                              decltype(as_expr(std::forward<L>(l))),
                              decltype(as_expr(std::forward<R>(r)))>{
        as_expr(std::forward<L>(l)), as_expr(std::forward<R>(r))});
  }

  template <typename L,
            typename R,
            std::enable_if_t<(traits::is_arg_expr_v<L>
                              || traits::is_arg_expr_v<R>),
                             int> = 0>
  constexpr auto operator>=(L &&l, R &&r) {
    return make_pred(bin_expr<std::greater_equal<>,
                              decltype(as_expr(std::forward<L>(l))),
                              decltype(as_expr(std::forward<R>(r)))>{
        as_expr(std::forward<L>(l)), as_expr(std::forward<R>(r))});
  }

  // Invokes a guard predicate with the given value.
  //
  // If the predicate is a guard_predicate_tag (tuple_predicate,
  // pred_and, etc.), it is called directly. Otherwise, if the value
  // is a tuple, it is unpacked via std::apply so that raw callables
  // receive individual elements.
  namespace detail {

    // Detects whether T is a std::tuple specialization.
    template <typename T>
    struct is_tuple : std::false_type {};

    template <typename... Ts>
    struct is_tuple<std::tuple<Ts...>> : std::true_type {};

    template <typename T>
    inline constexpr bool is_tuple_v = is_tuple<T>::value;

    template <typename Pred, typename Tuple, std::size_t... I>
    constexpr decltype(auto) invoke_from_tuple_impl(
        Pred &&pred, Tuple &&tuple, std::index_sequence<I...>) {
      return std::forward<Pred>(pred)(
          std::get<I>(std::forward<Tuple>(tuple))...);
    }

    template <typename Pred, typename Tuple>
    constexpr decltype(auto) invoke_from_tuple(Pred  &&pred,
                                               Tuple &&tuple) {
      using tuple_t = std::remove_reference_t<Tuple>;
      return invoke_from_tuple_impl(
          std::forward<Pred>(pred),
          std::forward<Tuple>(tuple),
          std::make_index_sequence<std::tuple_size_v<tuple_t>>{});
    }

    template <typename Pred, typename T>
    constexpr bool invoke_guard(const Pred &pred, T &&v) {
      if constexpr (std::is_base_of_v<traits::guard_predicate_tag,
                                      std::decay_t<Pred>>) {
        return static_cast<bool>(pred(std::forward<T>(v)));
      }
      else if constexpr (is_tuple_v<std::decay_t<T>>) {
        return static_cast<bool>(
            invoke_from_tuple(pred, std::forward<T>(v)));
      }
      else {
        return static_cast<bool>(pred(std::forward<T>(v)));
      }
    }

  } // namespace detail

  // Guard wrapper that makes a callable participate in guard
  // composition.
  template <typename Fn>
  struct callable_guard : traits::guard_predicate_tag {
    Fn fn;

    constexpr explicit callable_guard(Fn f) : fn(std::move(f)) {
    }

    template <typename... Args>
    constexpr bool operator()(Args &&...args) const {
      if constexpr (sizeof...(Args) == 1) {
        // guarded_pattern passes one tuple-like binding object here.
        return detail::invoke_guard(fn, std::forward<Args>(args)...);
      }
      else {
        // Direct multi-argument calls come from composed guard
        // predicates.
        return static_cast<bool>(fn(std::forward<Args>(args)...));
      }
    }
  };

  template <typename Fn>
  constexpr auto make_callable_guard(Fn &&fn) {
    return callable_guard<std::decay_t<Fn>>(std::forward<Fn>(fn));
  }

  // Logical AND for guard predicates.
  template <typename L, typename R>
  struct pred_and : traits::guard_predicate_tag {
    L lhs;
    R rhs;

    constexpr pred_and(L l, R r)
        : lhs(std::move(l)), rhs(std::move(r)) {
    }

    template <typename T>
    constexpr bool operator()(T &&v) const {
      return detail::invoke_guard(lhs, v)
             && detail::invoke_guard(rhs, v);
    }
  };

  // Logical OR for guard predicates.
  template <typename L, typename R>
  struct pred_or : traits::guard_predicate_tag {
    L lhs;
    R rhs;

    constexpr pred_or(L l, R r)
        : lhs(std::move(l)), rhs(std::move(r)) {
    }

    template <typename T>
    constexpr bool operator()(T &&v) const {
      return detail::invoke_guard(lhs, v)
             || detail::invoke_guard(rhs, v);
    }
  };

  // Computes maximum arg index used by a tuple guard predicate.
  template <typename T>
  struct max_tuple_guard_index
      : std::integral_constant<std::size_t, 0> {};

  template <typename E>
  struct max_tuple_guard_index<tuple_predicate<E>>
      : std::integral_constant<std::size_t, max_arg_index_v<E>> {};

  template <typename L, typename R>
  struct max_tuple_guard_index<pred_and<L, R>>
      : std::integral_constant<
            std::size_t,
            (max_tuple_guard_index<std::decay_t<L>>::value
                     > max_tuple_guard_index<std::decay_t<R>>::value
                 ? max_tuple_guard_index<std::decay_t<L>>::value
                 : max_tuple_guard_index<std::decay_t<R>>::value)> {
  };

  template <typename L, typename R>
  struct max_tuple_guard_index<pred_or<L, R>>
      : std::integral_constant<
            std::size_t,
            (max_tuple_guard_index<std::decay_t<L>>::value
                     > max_tuple_guard_index<std::decay_t<R>>::value
                 ? max_tuple_guard_index<std::decay_t<L>>::value
                 : max_tuple_guard_index<std::decay_t<R>>::value)> {
  };

  template <typename T>
  inline constexpr std::size_t
      max_tuple_guard_index_v = max_tuple_guard_index<
          std::decay_t<T>>::value;

  // Logical AND operator overload for guard predicates.
  template <typename L,
            typename R,
            std::enable_if_t<traits::is_guard_predicate_v<L>
                                 || traits::is_guard_predicate_v<R>,
                             int> = 0>
  constexpr auto operator&&(L &&l, R &&r) {
    return pred_and<std::decay_t<L>, std::decay_t<R>>{
        std::forward<L>(l), std::forward<R>(r)};
  }

  // Logical OR operator overload for guard predicates.
  template <typename L,
            typename R,
            std::enable_if_t<traits::is_guard_predicate_v<L>
                                 || traits::is_guard_predicate_v<R>,
                             int> = 0>
  constexpr auto operator||(L &&l, R &&r) {
    return pred_or<std::decay_t<L>, std::decay_t<R>>{
        std::forward<L>(l), std::forward<R>(r)};
  }

  // Pattern wrapper that applies a predicate guard to an inner
  // pattern.
  template <typename Inner, typename Pred>
  struct guarded_pattern
      : base::pattern_base<guarded_pattern<Inner, Pred>>,
        base::binding_pattern_base<guarded_pattern<Inner, Pred>> {
    Inner inner;
    Pred  pred;

    // Constructs guarded pattern with inner pattern and predicate.
    template <typename I, typename P>
    constexpr guarded_pattern(I &&i, P &&p)
        : inner(std::forward<I>(i)), pred(std::forward<P>(p)) {
    }

    // Attempts to match subject against guarded pattern.
    template <typename Subject>
    constexpr bool match(Subject &&s) const
        noexcept(noexcept(inner.match(std::forward<Subject>(s)))
                 && noexcept(inner.bind(std::forward<Subject>(s)))) {

      if (!inner.match(std::forward<Subject>(s)))
        return false;

      auto bound    = inner.bind(std::forward<Subject>(s));
      using bound_t = std::decay_t<decltype(bound)>;

      constexpr std::size_t N = std::tuple_size_v<bound_t>;

      if constexpr (pat::traits::is_tuple_guard_predicate_v<Pred>) {
        // compile-time bounds check: max arg index must be < N
        core::common::static_assert_tuple_guard_index<
            pat::mod::max_tuple_guard_index_v<Pred>,
            N>();

        return static_cast<bool>(
            pred(bound)); // tuple-level predicate
      }
      else {
        // Callable guard: lambda or custom functor.
        // Also handles binary_predicate via
        // tuple expansion for single-element bindings.
        return static_cast<bool>(
            detail::invoke_from_tuple(pred, bound));
      }
    }

    // Binds subject using inner pattern's binding logic.
    template <typename Subject>
    constexpr decltype(auto) bind(Subject &&subject) const noexcept(
        noexcept(inner.bind(std::forward<Subject>(subject)))) {
      return inner.bind(std::forward<Subject>(subject));
    }
  };

} // namespace ptn::detail::pat::mod

namespace ptn::detail::pat::base {

  // Binding contract specialization for guarded_pattern.
  template <typename Inner, typename Pred, typename Subject>
  struct default_binding_args<mod::guarded_pattern<Inner, Pred>,
                              Subject> {
    using type = typename binding_args<Inner, Subject>::type;
  };

  template <typename Inner, typename Pred, typename Subject>
  struct default_narrowed_subject<mod::guarded_pattern<Inner, Pred>,
                                  Subject>
      : narrowed_subject<std::decay_t<Inner>, Subject> {};
} // namespace ptn::detail::pat::base
