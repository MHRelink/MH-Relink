// Included inside the comforts section; no unrelated settings.
    if (game_has("eat_fast")) {
        static const char* const values[] = {"off", "on", "faster"};
        int now = 0;
        for (int i = 0; i < 3; ++i) {
            if (c.eat_fast == values[i]) now = i;
        }
        if (is_on(c.eat_fast) && now == 0) now = 1;
        add_choice(r, "qol.eat", "Eat and drink faster", now,
                   {tr("Off"), say("As Speed Eating", "Como Comer rápido"), say("Faster still", "Más rápido aún")},
                   [&c](int i) { c.eat_fast = values[std::clamp(i, 0, 2)]; }, "eat_fast");
    }
