#pragma once
#include <functional>
#include <vector>

class Undo
{
    std::vector<std::function<void()>> actions;
public:
    Undo() = default;
    Undo(const Undo&) = delete;
    Undo& operator=(const Undo&) = delete;
    template<class F> void add(F action) { actions.emplace_back(std::move(action)); }
    void commit() { actions.clear(); }
    bool rollback() noexcept
    {
        bool ok = true;
        for (auto it = actions.rbegin(); it != actions.rend(); ++it)
            try { (*it)(); } catch (...) { ok = false; }
        actions.clear();
        return ok;
    }
    ~Undo() { rollback(); }
};
