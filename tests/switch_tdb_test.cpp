#include "check.h"
#include "library/switch_tdb.h"

#include <string>

int main() {
  constexpr const char* kXml = R"(<?xml version="1.0" encoding="UTF-8"?>
<datafile>
  <SwitchTdb version="1" games="3"/>
  <game name="Super Smash Bros. Ultimate">
    <id>AAABA</id><type>Switch</type><region>ALL</region>
    <locale lang="EN"><title>Super Smash Bros. Ultimate</title><synopsis>x</synopsis></locale>
    <locale lang="JA"><title>大乱闘スマッシュブラザーズ SPECIAL</title></locale>
  </game>
  <game name="Metal Slug">
    <id>BBBJP</id><type>Switch</type><region>NTSC-J</region>
    <locale lang="EN"><title>Metal Slug</title></locale>
  </game>
  <game name="Metal Slug">
    <id>BBBEU</id><type>Switch</type><region>PAL</region>
    <locale lang="EN"><title>Metal Slug</title></locale>
  </game>
  <game name="Metal Slug">
    <id>BBBES</id><type>eShop</type><region>ALL</region>
    <locale lang="EN"><title>Metal Slug</title></locale>
  </game>
  <game name="ACA NEOGEO METAL SLUG 3">
    <id>AB2WA</id><type>eShop</type><region>ALL</region>
    <locale lang="EN"><title>ACA NEOGEO METAL SLUG 3</title></locale>
  </game>
  <game name="Some Demo">
    <id>DDDDD</id><type>Demo</type><region>ALL</region>
    <locale lang="EN"><title>Some Demo</title></locale>
  </game>
</datafile>)";
  borne::SwitchTdb tdb;
  CHECK(tdb.empty());
  tdb.addXml(kXml);
  CHECK(!tdb.empty());

  const auto smash = tdb.coverUrls("Super Smash Bros. Ultimate [01006A800016E000][v0]", "");
  CHECK(!smash.empty());
  CHECK(smash.front() == "https://art.gametdb.com/switch/coverM/US/AAABA.jpg");

  // The European box first, in the desktop's language, then the eShop case before the Japanese box.
  const auto slug = tdb.coverUrls("Metal Slug (Europe)", "de");
  CHECK(slug.front() == "https://art.gametdb.com/switch/coverM/DE/BBBEU.jpg");
  CHECK(slug[4] == "https://art.gametdb.com/switch/coverM/DE/BBBES.jpg");

  // An eShop game has GameTDB's case; other kinds of entries are no games.
  CHECK(tdb.coverUrls("ACA NEOGEO METAL SLUG 3 [0100BA8001DC6000][v1.0.2]", "").front() == "https://art.gametdb.com/switch/coverM/US/AB2WA.jpg");
  CHECK(tdb.coverUrls("Some Demo", "").empty());
  CHECK(tdb.coverUrls("Unknown Game", "").empty());
}
