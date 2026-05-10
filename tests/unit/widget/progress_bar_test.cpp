#include "progress_bar.hpp"
#include <cassert>
#include <cstdio>

int main() {
    // Layout: default height, wide width
    {
        gui::ProgressBarRenderObject bar(0.5f);
        gui::Constraints c{0, 400, 0, 100};
        bar.layout(c);
        assert(bar.rect().width == 400);
        assert(bar.rect().height == bar.kDefaultHeight);
    }

    // Layout: constrained width
    {
        gui::ProgressBarRenderObject bar(0.25f);
        gui::Constraints c{0, 100, 0, 50};
        bar.layout(c);
        assert(bar.rect().width == 100);
        assert(bar.rect().height == bar.kDefaultHeight);
    }

    // Value: default is 0
    {
        gui::ProgressBarRenderObject bar;
        assert(bar.value() == 0.0f);
    }

    // Value: clamps to [0, 1]
    {
        gui::ProgressBarRenderObject bar(1.5f);
        assert(bar.value() == 1.0f);
    }
    {
        gui::ProgressBarRenderObject bar(-0.5f);
        assert(bar.value() == 0.0f);
    }

    // setValue updates and clamps
    {
        gui::ProgressBarRenderObject bar(0.3f);
        bar.setValue(0.8f);
        assert(bar.value() == 0.8f);
        bar.setValue(2.0f);
        assert(bar.value() == 1.0f);
        bar.setValue(-1.0f);
        assert(bar.value() == 0.0f);
    }

    std::printf("All ProgressBar tests passed!\n");
    return 0;
}
