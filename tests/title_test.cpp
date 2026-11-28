#include "check.h"
#include "library/title.h"

using borne::switchTitleId;
using borne::titleFromFileName;

int main() {
  CHECK(titleFromFileName("1080 Avalanche") == "1080 Avalanche");
  CHECK(titleFromFileName("007 - Nightfire (Germany)") == "007 - Nightfire");
  CHECK(titleFromFileName("Baten Kaitos Origins (Disc 2)") == "Baten Kaitos Origins (Disc 2)");
  CHECK(titleFromFileName("ACA NEOGEO METAL SLUG 3 [0100BA8001DC6000][v1.0.2]") == "ACA NEOGEO METAL SLUG 3");
  CHECK(titleFromFileName("Asterix_and_Obelix_XXL_2__switch-xci.com__v0_") == "Asterix and Obelix XXL 2 switch-xci.com v0");
  CHECK(titleFromFileName("Army of Ruin [0100F8601977A000]ok") == "Army of Ruin ok");
  CHECK(titleFromFileName("Broken [tag") == "Broken");
  CHECK(titleFromFileName("[only tags]") == "[only tags]");

  CHECK(switchTitleId("ACA NEOGEO METAL SLUG 3 [0100BA8001DC6000][v1.0.2]") == "0100BA8001DC6000");
  CHECK(switchTitleId("Afterparty [0100db100bbce000][v1.4.24]ok") == "0100DB100BBCE000");
  CHECK(switchTitleId("ATOM RPG [v1.1.81]").empty());
  CHECK(switchTitleId("Short [0100DB]").empty());
  return 0;
}
