// SPDX-License-Identifier: MIT
#include "spo.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>
static spo_config config(const char *path) {
    spo_config c{};
    c.struct_size = sizeof(c);
    c.abi_version = SPO_ABI_VERSION;
    c.flags = SPO_INIT_NO_RENDER | SPO_INIT_NO_SAMPLER_THREAD;
    c.port_name = "Test";
    c.config_path = path;
    return c;
}
static const char *const names[] = {"One", "Two", "Three"};
static void ran(spo_id, void *user) {
    ++*static_cast<int *>(user);
}
int main() {
    char path[] = "/tmp/spo-cpp-XXXXXX";
    const int file = mkstemp(path);
    assert(file >= 0);
    close(file);
    int runs = 0;
    {
        std::atomic<bool> on{true};
        std::atomic<int> pick{1}, level{50};
        spo::session overlay(config(path));
        assert(overlay.result() == SPO_OK);
        spo::page game("game", "Game");
        game.toggle("on", "On", "Help", on)
            .choice("pick", "Pick", "Help", names, pick)
            .integer("level", "Level", "Help", 0, 100, 25, level)
            .action("run", "Run", "Help", ran, &runs);
        assert(game.result() == SPO_OK);
        assert(on && pick == 1 && level == 50);
        assert(spo_option_set(1, 0) == SPO_OK && !on);
        assert(spo_option_set(2, 2) == SPO_OK && pick == 2);
        assert(spo_option_set(2, 3) != SPO_OK && pick == 2);
        assert(spo_option_set(3, 75) == SPO_OK && level == 75);
        assert(spo_config_save() == SPO_OK);
    }
    {
        std::atomic<bool> on{true};
        std::atomic<int> pick{0};
        spo::session overlay(config(path));
        spo::page game("game", "Game");
        game.toggle("on", "On", "Help", on).choice("pick", "Pick", "Help", names, pick);
        assert(game.result() == SPO_OK && !on && pick == 2);
        spo::page again("game", "Game");
        again.toggle("other", "Other", "Help", on);
        assert(again.result() == SPO_INVALID);
        game.toggle("on", "On", "Help", on).toggle("last", "Last", "Help", on);
        assert(game.result() == SPO_INVALID);
    }
    unlink(path);
    std::puts("cpp: pages, options, saved values and errors passed");
}
