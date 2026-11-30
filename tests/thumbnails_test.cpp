#include "check.h"
#include "library/thumbnails.h"

using borne::looseTitle;
using borne::thumbnailName;
using borne::ThumbnailIndex;

int main() {
  CHECK(thumbnailName("Mario & Luigi: Superstar") == "Mario _ Luigi_ Superstar");
  CHECK(looseTitle("7th Saga, The (U) [!]") == "7thsaga");
  CHECK(looseTitle("The 7th Saga (USA)") == "7thsaga");
  CHECK(looseTitle("Disney's Aladdin (Europe)") == "aladdin");
  CHECK(looseTitle("Kirby's Dream Course (U)") == "kirbysdreamcourse");

  ThumbnailIndex index;
  CHECK(index.empty());
  for (const char* file : {"7th Saga, The (USA).png", "Aladdin (Japan).png", "Aladdin (Europe).png", "Super Metroid (Japan, USA) (En).png",
                           "readme.md", "F-Zero (USA).png", "Bust-A-Move (Japan).png", "Puzzle Bobble (Europe).png", "Puzzle Bobble (USA).png"}) {
    index.add(file);
  }
  CHECK(!index.empty());
  CHECK(index.match("F-Zero (USA)") == "F-Zero (USA)");
  CHECK(index.match("7th Saga, The (U) [!]") == "7th Saga, The (USA)");
  CHECK(index.match("Disney's Aladdin (G)") == "Aladdin (Europe)");
  CHECK(index.match("Super Metroid (E) [!]") == "Super Metroid (Japan, USA) (En)");
  CHECK(index.match("Unknown Game (U)").empty());
  CHECK(index.match("Puzzle Bobble / Bust-A-Move") == "Puzzle Bobble (Europe)");
  CHECK(index.match("Bust-A-Move 4 / Puzzle Bobble") == "Puzzle Bobble (Europe)");
  CHECK(index.match("Genji / Unknown").empty());

  const std::string tree = R"({"sha":"abc","tree":[{"path":"Named_Boxarts","sha":"0123abcd","type":"tree"},{"path":"Named_Titles","sha":"ff","type":"tree"}]})";
  CHECK(borne::treeSha(tree, "Named_Boxarts") == "0123abcd");
  CHECK(borne::treeSha(tree, "Named_Snaps").empty());
  CHECK(borne::treePaths(tree).size() == 2);
  CHECK(borne::treePaths("nonsense").empty());

  CHECK(borne::thumbnailUrl("Nintendo_-_Super_Nintendo_Entertainment_System", borne::kBoxarts, "7th Saga, The (USA)") ==
        "https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Super_Nintendo_Entertainment_System/master/Named_Boxarts/"
        "7th%20Saga%2C%20The%20%28USA%29.png");
  return 0;
}
