#include "app/application.h"
#include "borne_build_info.h"
#include "core/application_identity.h"

#include <print>
#include <string_view>

int main(int argc, char* argv[]) {
  setApplicationIdentity({.name = "borne", .envPrefix = "BORNE"});
  borne::Launch launch;
  for (int index = 1; index < argc; ++index) {
    const std::string_view argument(argv[index]);
    if (argument == "--version") {
      std::println("borne {}", BORNE_VERSION);
      return 0;
    }
    if (argument == "--help") {
      std::println(
          "Usage: borne\n"
          "       borne --action NAME [PARAMETER]\n\n"
          "--action runs a named action, in the running Borne when there is one; the README lists them."
      );
      return 0;
    }
    if (argument == "--action" && index + 1 < argc) {
      launch.action = argv[++index];
      if (index + 1 < argc && argv[index + 1][0] != '-') {
        launch.parameter = argv[++index];
      }
      continue;
    }
    std::println(stderr, "borne: unknown argument {}", argument);
    return 2;
  }
  return borne::runApplication(launch);
}
