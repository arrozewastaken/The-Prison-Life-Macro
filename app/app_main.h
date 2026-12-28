#pragma once

#include "app_context.h"

namespace smu::app {

struct AppMainConfig {
    const char* title = "The Prison Life Macro v1.1 (TPM build 011)";
    int defaultWidth = 1280;
    int defaultHeight = 800;
};

bool SetWorkingDirectoryToExecutablePath();

int RunSharedApp(AppContext& context, const AppMainConfig& config = {});

} // namespace smu::app
