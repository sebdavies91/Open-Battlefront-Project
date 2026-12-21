#pragma once

// Client-local semantic importance. Shape priority (lines, electricity, trails)
// remains separate: an ordinary sprite can be the visible core of a power or
// item, while a large gunfire cloud is still expendable decoration.
extern int fxPriorityFloor;

class FX_PriorityScope {
    int previous;
public:
    explicit FX_PriorityScope(int priority, bool inherit = true)
        : previous(fxPriorityFloor)
    {
        if (priority < 0 || priority > 2) priority = 0;
        fxPriorityFloor = inherit && previous > priority ? previous : priority;
    }
    ~FX_PriorityScope() { fxPriorityFloor = previous; }
private:
    FX_PriorityScope(const FX_PriorityScope &);
    FX_PriorityScope &operator=(const FX_PriorityScope &);
};
