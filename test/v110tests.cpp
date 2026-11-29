#include "doctest.h"
#include "../source/vm.h"
#include "../source/PicoRam.h"
#include "../source/Input.h"
#include "../source/BBSClient.h"
#include "stubhost.h"

#include <sys/stat.h>
#include <cstdio>
#include <cstring>
#include <string>

TEST_CASE("v1.1.0: 2-Player DualShock 4 / Input API") {
    PicoRam ram;
    ram.Reset();
    Input input(&ram);

    // Press P1 Right (bit 1) and P2 X (bit 5) + P2 Left (bit 0)
    input.SetState(P8_KEY_RIGHT, P8_KEY_RIGHT, P8_KEY_X | P8_KEY_LEFT, P8_KEY_X | P8_KEY_LEFT);

    CHECK(input.btn(1, 0) == true);
    CHECK(input.btn(0, 0) == false);
    CHECK(input.btn(5, 1) == true);
    CHECK(input.btn(0, 1) == true);
    CHECK(input.btn(1, 1) == false);
    CHECK(input.btn(0, 2) == false);

    CHECK(input.btnp(5, 1) == true);
    CHECK(input.btnp(0, 1) == true);

    // Check PICO-8 hardware RAM mirrors both players
    CHECK(ram.hwState.buttonStates[0] == P8_KEY_RIGHT);
    CHECK(ram.hwState.buttonStates[1] == (P8_KEY_X | P8_KEY_LEFT));

    // Check 16-bit btn() bitfield (P1 low byte, P2 high byte)
    uint16_t bf = input.btn();
    CHECK((bf & 0xFF) == P8_KEY_RIGHT);
    CHECK(((bf >> 8) & 0xFF) == (P8_KEY_X | P8_KEY_LEFT));

    // Next frame still held: btnp should clear until repeatDelay (15 frames)
    input.SetState(0, P8_KEY_RIGHT, 0, P8_KEY_X | P8_KEY_LEFT);
    CHECK(input.btn(5, 1) == true);
    CHECK(input.btnp(5, 1) == false);
}

TEST_CASE("v1.1.0: Quick Save and Quick Load via Eris round-trip") {
    mkdir("/tmp/picoplay_test", 0777);
    mkdir("/tmp/picoplay_test/states", 0777);

    // Write a tiny real .p8 test cart to /tmp/picoplay_test/qs_test.p8
    const char* cartPath = "/tmp/picoplay_test/qs_test.p8";
    {
        FILE* f = fopen(cartPath, "w");
        REQUIRE(f != nullptr);
        fprintf(f,
            "pico-8 cartridge // http://www.pico-8.com\n"
            "version 35\n"
            "__lua__\n"
            "counter = 0\n"
            "function _init()\n"
            "  counter = 10\n"
            "  poke(0x4300, 10)\n"
            "end\n"
            "function _update60()\n"
            "  counter += 1\n"
            "  poke(0x4300, counter)\n"
            "end\n"
            "function _draw()\n"
            "  cls(0)\n"
            "  pset(1, 1, 7)\n"
            "end\n"
        );
        fclose(f);
    }

    StubHost host;
    Vm vm(&host);

    REQUIRE(vm.LoadCart(cartPath, false) == true);
    vm.vm_run();

    // Advance 5 frames -> counter becomes 15
    for (int i = 0; i < 5; i++) {
        REQUIRE(vm.Step() == true);
    }
    uint8_t savedVal = vm.vm_peek(0x4300);
    CHECK(savedVal == 15);

    // Open pause menu (realistic PS4 sofa flow) and Quick Save
    vm.togglePauseMenu();
    REQUIRE(vm.IsPaused() == true);
    REQUIRE(vm.SaveQuickState() == true);
    REQUIRE(vm.HasQuickState() == true);
    vm.togglePauseMenu();

    // Advance 20 more frames -> counter reaches 35
    for (int i = 0; i < 20; i++) {
        REQUIRE(vm.Step() == true);
    }
    CHECK(vm.vm_peek(0x4300) == 35);

    // Open pause menu and Quick Load
    vm.togglePauseMenu();
    REQUIRE(vm.LoadQuickState() == true);
    vm.togglePauseMenu();

    // Value immediately restored to 15, and stepping 1 more frame increments cleanly to 16!
    CHECK(vm.vm_peek(0x4300) == 15);
    REQUIRE(vm.Step() == true);
    CHECK(vm.vm_peek(0x4300) == 16);

    remove(cartPath);
}

TEST_CASE("v1.1.0: Favorites persistence round-trip") {
    mkdir("/tmp/picoplay_test", 0777);
    remove("/tmp/picoplay_test/favorites.txt");

    StubHost host;
    Vm vm(&host);

    CHECK(vm.GetFavorites().empty());
    CHECK(vm.ToggleFavorite("/app0/carts/celeste.p8.png") == true);
    CHECK(vm.ToggleFavorite("/data/picoplay/carts/slipways.p8.png") == true);

    auto favs = vm.GetFavorites();
    REQUIRE(favs.size() == 2);
    CHECK(favs[0] == "celeste.p8.png");
    CHECK(favs[1] == "slipways.p8.png");

    // Toggle off
    CHECK(vm.ToggleFavorite("/data/picoplay/carts/celeste.p8.png") == false);
    favs = vm.GetFavorites();
    REQUIRE(favs.size() == 1);
    CHECK(favs[0] == "slipways.p8.png");

    remove("/tmp/picoplay_test/favorites.txt");
}

TEST_CASE("v1.1.0: Live Lexaloffle BBS Search") {
    mkdir("/tmp/picoplay_test", 0777);
    auto results = BBSClient::SearchCarts("celeste", "/tmp/picoplay_test");
    REQUIRE(results.size() >= 1);
    CHECK(!results[0].id.empty());
    CHECK(!results[0].title.empty());
    CHECK(!results[0].author.empty());
    CHECK(results[0].filename.find(".p8.png") != std::string::npos);
}
