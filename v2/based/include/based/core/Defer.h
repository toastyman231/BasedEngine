#pragma once

#include <iostream>
#include <utility>

template <typename F>
class Defer {
    F func;
public:
    explicit Defer(F&& f) : func(std::forward<F>(f)) {}
    ~Defer() { func(); }
};

struct DeferHelper {
    template <typename F>
    Defer<F> operator+(F&& f) {
        return Defer<F>(std::forward<F>(f));
    }
};

// The trick relies on operator+ precedence 
#define DEFER_CONCAT_EX(a, b) a##b
#define DEFER_CONCAT(a, b) DEFER_CONCAT_EX(a, b)
#define DEFER auto DEFER_CONCAT(_defer_var_, __COUNTER__) = DeferHelper() + [&]()

