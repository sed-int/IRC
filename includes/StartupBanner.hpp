#pragma once
#include <iosfwd>
#include "RuntimeOptions.hpp"
void PrintStartupBanner(std::ostream& output, const RuntimeOptions& options, int boundPort);
