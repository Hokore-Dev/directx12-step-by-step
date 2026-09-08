#include "app.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>

int main()
{
    App app;

    try
    {
        AppInit(app, L"10 · 창 크기 바꾸기");

        while (AppPump(app))
        {
            const float t = static_cast<float>(app.Frame) * 0.01f;
            const float clearColor[4] = {
                0.10f + 0.10f * std::sin(t),
                0.12f + 0.10f * std::sin(t + 2.1f),
                0.18f + 0.10f * std::sin(t + 4.2f),
                1.0f,
            };

            BeginFrame(app, clearColor);
            EndFrame(app);
        }

        AppShutdown(app);
    }
    catch (const std::exception& e)
    {
        std::printf("\n[에러] %s\n", e.what());
        return 1;
    }

    return 0;
}
