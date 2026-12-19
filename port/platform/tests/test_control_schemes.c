/* The control schemes' defaults (port/include/port/control_schemes.h): each keyboard scheme as docs/CONTROLS.md's
 * table gives it, no key or button on two actions inside a scheme, the slots each scheme fills, the standard's
 * points (E examines with the mouse, Q / E turn without it), and the old defaults the migration knows.
 *
 *   st_control_schemes_test docs/CONTROLS.md */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <port/control_schemes.h>
#include <port/controls.h>

static int failures;

#define CHECK(x) check((x), #x, __LINE__)
static void check(int ok, const char *what, int line) {
    if (!ok) {
        fprintf(stderr, "test_control_schemes.c:%d: %s\n", line, what);
        failures++;
    }
}

/* the action of a settings key ("interact"), -1 none (the ids as port/platform/controls.c has them) */
static const char *const action_ids[PORT_ACT_COUNT] = {
    "forward", "back", "strafe_left", "strafe_right", "turn_left", "turn_right", "look_up", "look_down",
    "look_center", "right_hand", "left_hand", "cast_right", "cast_left", "swap_right", "swap_left", "interact",
    "quick_items", "menu", "pause", "pad_l1", "pad_r1", "cancel", "release_mouse", "stats", "map", "fast_forward",
    "cinematic_camera", "fly_up", "fly_down", "fly_fast",
};

static int action_of(const char *id) {
    int a;

    for (a = 0; a < PORT_ACT_COUNT; a++) {
        if (strcmp(action_ids[a], id) == 0) {
            return a;
        }
    }
    return -1;
}

/* the names of a binding list ("E, Mouse Middle"), trimmed, at most 8 */
static int split(const char *text, char names[8][32]) {
    int n = 0;
    const char *p = text;

    while (*p && n < 8) {
        const char *end = strchr(p, ',');
        size_t len = end != NULL ? (size_t)(end - p) : strlen(p);

        while (len > 0 && isspace((unsigned char)*p)) {
            p++;
            len--;
        }
        while (len > 0 && isspace((unsigned char)p[len - 1])) {
            len--;
        }
        if (len > 0 && len < 32) {
            memcpy(names[n], p, len);
            names[n++][len] = 0;
        }
        if (end == NULL) {
            break;
        }
        p = end + 1;
    }
    return n;
}

static int same_name(const char *a, const char *b) {
    for (; *a && *b; a++, b++) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
    }
    return *a == *b;
}

/* a key of the cinematic camera's flight may be another action's that waits while it flies (the game gets only the menu
 * and the pause then), not one that flies the camera */
static int may_share(int a, int b) {
    int flight_a = a > PORT_ACT_CINEMATIC, flight_b = b > PORT_ACT_CINEMATIC, other = flight_a ? b : a;

    return flight_a != flight_b && other > PORT_ACT_LOOK_DOWN && other != PORT_ACT_MENU && other != PORT_ACT_PAUSE &&
           other != PORT_ACT_CINEMATIC;
}

/* no name on two actions of the scheme; each action within its slots and of its kind */
static void test_scheme(int scheme) {
    int a, b, i, j;

    for (a = 0; a < PORT_ACT_COUNT; a++) {
        char names[8][32];
        int n = split(port_scheme_binds(scheme, a), names);

        if (scheme == PORT_SCHEME_CONTROLLER) {
            CHECK(n <= PORT_CONTROLS_MAX_BINDS - PORT_CONTROLS_KEY_BINDS);
        } else {
            CHECK(n <= PORT_CONTROLS_KEY_BINDS);
        }
        for (i = 0; i < n; i++) {
            int pad = strncmp(names[i], "Pad ", 4) == 0;
            int mouse = strncmp(names[i], "Mouse ", 6) == 0 || strncmp(names[i], "Wheel ", 6) == 0;

            CHECK(pad == (scheme == PORT_SCHEME_CONTROLLER));
            if (scheme == PORT_SCHEME_KEYBOARD && mouse) {
                fprintf(stderr, "keyboard only: %s on %s\n", names[i], action_ids[a]);
                failures++;
            }
            for (b = a + 1; b < PORT_ACT_COUNT; b++) {
                char other[8][32];
                int m = split(port_scheme_binds(scheme, b), other);

                for (j = 0; j < m; j++) {
                    if (same_name(names[i], other[j]) && !may_share(a, b)) {
                        fprintf(stderr, "%s: %s on both %s and %s\n", port_scheme_id(scheme), names[i],
                            action_ids[a], action_ids[b]);
                        failures++;
                    }
                }
            }
        }
    }
}

static int bound(int scheme, int action, const char *name) {
    char names[8][32];
    int n = split(port_scheme_binds(scheme, action), names), i;

    for (i = 0; i < n; i++) {
        if (same_name(names[i], name)) {
            return 1;
        }
    }
    return 0;
}

/* the standard (team poll 2026-12-13): E examines with the mouse; no turn keys but the arrows there; without a mouse
 * Q / E turn and F examines; magic on 1 / 2 in both */
static void test_standard(void) {
    CHECK(strcmp(port_scheme_binds(PORT_SCHEME_KEYBOARD_MOUSE, PORT_ACT_INTERACT), "E, Mouse Middle") == 0);
    CHECK(strcmp(port_scheme_binds(PORT_SCHEME_KEYBOARD_MOUSE, PORT_ACT_TURN_LEFT), "Left") == 0);
    CHECK(strcmp(port_scheme_binds(PORT_SCHEME_KEYBOARD_MOUSE, PORT_ACT_TURN_RIGHT), "Right") == 0);
    CHECK(bound(PORT_SCHEME_KEYBOARD, PORT_ACT_TURN_LEFT, "Q") && bound(PORT_SCHEME_KEYBOARD, PORT_ACT_TURN_RIGHT, "E"));
    CHECK(bound(PORT_SCHEME_KEYBOARD, PORT_ACT_INTERACT, "F"));
    CHECK(bound(PORT_SCHEME_KEYBOARD, PORT_ACT_LOOK_UP, "R") && bound(PORT_SCHEME_KEYBOARD, PORT_ACT_LOOK_DOWN, "V"));
    for (int s = PORT_SCHEME_KEYBOARD_MOUSE; s <= PORT_SCHEME_KEYBOARD; s++) {
        CHECK(bound(s, PORT_ACT_CAST_RIGHT, "1") && bound(s, PORT_ACT_CAST_LEFT, "2"));
        CHECK(bound(s, PORT_ACT_FORWARD, "W") && bound(s, PORT_ACT_PAUSE, "Return"));
    }
    CHECK(strcmp(port_scheme_binds(PORT_SCHEME_CONTROLLER, PORT_ACT_FAST_FORWARD), "Pad rightstick") == 0);
    CHECK(strcmp(port_scheme_binds(PORT_SCHEME_CONTROLLER, PORT_ACT_INTERACT), "") == 0);
    /* the words */
    for (int s = 0; s < PORT_SCHEME_COUNT; s++) {
        CHECK(port_scheme_of(port_scheme_id(s)) == s);
    }
    CHECK(port_scheme_of("mouse") == -1 && port_scheme_of(NULL) == -1);
    CHECK(strcmp(port_scheme_title(PORT_SCHEME_KEYBOARD), "Keyboard Only") == 0);
    /* the old defaults (the migration) */
    CHECK(strcmp(port_scheme_old_binds(PORT_ACT_INTERACT), "F, Mouse Middle") == 0);
    CHECK(strcmp(port_scheme_old_binds(PORT_ACT_TURN_RIGHT), "E, Right") == 0);
    CHECK(strcmp(port_scheme_old_binds(PORT_ACT_FAST_FORWARD), "`, Pad rightstick") == 0);
}

/* a table cell as a binding list: "-" none, "`` ` ``" the backtick */
static void cell_binds(const char *cell, char *out, size_t size) {
    char buf[256];
    char *p;

    snprintf(buf, sizeof buf, "%s", cell);
    while ((p = strstr(buf, "`` ` ``")) != NULL) {
        p[0] = '`';
        memmove(p + 1, p + 7, strlen(p + 7) + 1);
    }
    snprintf(out, size, "%s", strcmp(buf, "-") == 0 ? "" : buf);
}

static void trim(char *s) {
    char *p = s, *end;

    while (isspace((unsigned char)*p)) {
        p++;
    }
    memmove(s, p, strlen(p) + 1);
    for (end = s + strlen(s); end > s && isspace((unsigned char)end[-1]);) {
        *--end = 0;
    }
}

/* docs/CONTROLS.md section 1's table: | `id` | Keyboard and Mouse | Keyboard Only | Controller | ... */
static void test_doc(const char *path) {
    FILE *f = fopen(path, "r");
    char line[1024];
    int seen[PORT_ACT_COUNT] = {0}, a;

    if (f == NULL) {
        fprintf(stderr, "cannot open %s\n", path);
        failures++;
        return;
    }
    while (fgets(line, sizeof line, f)) {
        char cells[6][256];
        int n = 0;
        char *p = line, *bar;

        if (strncmp(line, "| `", 3) != 0) {
            continue;
        }
        p++;
        while (n < 6 && (bar = strstr(p, " |")) != NULL) {
            size_t len = (size_t)(bar - p);

            /* a cell may hold "`` ` ``" (with spaces and a bar after a space: none here) */
            if (len >= sizeof cells[0]) {
                len = sizeof cells[0] - 1;
            }
            memcpy(cells[n], p, len);
            cells[n][len] = 0;
            trim(cells[n]);
            n++;
            p = bar + 2;
        }
        if (n < 3 || cells[0][0] != '`') {
            continue;
        }
        {
            char id[64];
            size_t len = strcspn(cells[0] + 1, "`");

            if (len >= sizeof id) {
                continue;
            }
            memcpy(id, cells[0] + 1, len);
            id[len] = 0;
            a = action_of(id);
            if (a < 0 || seen[a]) {
                continue; /* (another table's key, or the action's second table) */
            }
            seen[a] = 1;
        }
        for (int s = PORT_SCHEME_KEYBOARD_MOUSE; s <= PORT_SCHEME_KEYBOARD; s++) {
            char want[256];

            cell_binds(cells[1 + s], want, sizeof want);
            if (strcmp(want, port_scheme_binds(s, a)) != 0) {
                fprintf(stderr, "%s, %s: the doc says \"%s\", the table \"%s\"\n", action_ids[a], port_scheme_id(s),
                    want, port_scheme_binds(s, a));
                failures++;
            }
        }
    }
    fclose(f);
    for (a = 0; a < PORT_ACT_COUNT; a++) {
        if (!seen[a]) {
            fprintf(stderr, "%s: not in %s's table\n", action_ids[a], path);
            failures++;
        }
    }
}

int main(int argc, char **argv) {
    for (int s = 0; s < PORT_SCHEME_COUNT; s++) {
        test_scheme(s);
    }
    test_standard();
    if (argc > 1) {
        test_doc(argv[1]);
    }
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("control schemes: ok\n");
    return 0;
}
