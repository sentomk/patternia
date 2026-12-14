# Policy Constraint Matching

Policy logic is usually a sequence of overlapping conditions.
Patternia turns those rules into an ordered case list.

```cpp
enum class Role {
  Guest,
  User,
  Admin
};

struct Request {
  Role role;
  int  resource_id;
  bool read_only;
};
```

## Naming Domain Predicates

```cpp
auto is_public_resource = [](int id) {
  return id >= 0 && id < 1000;
};
```

## Declaring the Rules

```cpp
bool allowed(const Request &req) {
  using namespace ptn::unqualified;
  constexpr auto request =
      ptn::has<&Request::role, &Request::resource_id, &Request::read_only>;

  return ptn::match(req) | on(
    request(Role::Admin, _, _)                        >> true,
    request(Role::User, $[_ >= 0], true)              >> true,
    request(Role::Guest, _[is_public_resource], _)    >> true,
    _ >> false
  );
}
```

## Why This Helps

Each rule is self-contained:

- the binding states which fields matter
- the guard states why the rule applies
- the handler states the outcome

That keeps policy code readable even when ordering matters.

The guest rule checks only the resource id with `_[is_public_resource]`.
