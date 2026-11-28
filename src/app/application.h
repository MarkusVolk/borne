#pragma once

#include <string>

namespace borne {
  struct Launch {
    // A named action to run once the window is there, with its parameter.
    std::string action;
    std::string parameter;
  };

  // Runs the launcher until its window closes. A second launch hands its action to the first.
  int runApplication(const Launch& launch);
} // namespace borne
