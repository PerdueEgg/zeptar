/*
 * The cinematic camera's flight, host side (port/include/port/cinematic.h): the cheat's settings, the key, the camera
 * stepped once a tick by the vblanks that passed (never the clock: a run repeats exactly), and what ends a flight.
 * Nothing here is game state: no save state holds it, and the settings last for the run only.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <port/cinematic.h>
#include <port/host.h>

#define MAX_STEP_VBLANKS 6     /* a longer gap (a menu, a hitch) moves the camera as this much */
#define REQUEST_VBLANKS 12     /* the key waits this long for a tick in play */
#define FILM_LEFT_S 60.0       /* a mod that forgot its film: this long after the last shot the player goes on */
#define PLAYER_JUMP 3000       /* the player moved this far in a tick: a warp */

static int enabled, log_on;
static int speed = 2000;
static int move_smoothing = 35, look_smoothing = 25; /* hundredths of a second */

static int flying;
static int start_asked;
static unsigned int start_vblank;
static int end_asked;
static unsigned int last_vblank, flights;
static double last_fraction; /* (port_tick_fraction: the camera moves by the ticks' even times) */
static PortCinematicMotion motion;
static PortCinematicAim aim;
static PortCinematicPlayer home; /* the player at the last tick */

/* a mod's film: the shot under way */
static struct {
    int on;       /* from its first shot to its end */
    int is_new;   /* the shot has not had a tick */
    int is_from_cut; /* nor had the one before it, without a time: `from` is where that one was */
    PortCinematicPose from, to;
    double at, seconds;
} film;

/* --cinematic-test */
enum { TEST_FLY, TEST_AT, TEST_END, TEST_OFF };
typedef struct {
    unsigned int vblank;
    int op;
    int arg[5];
} TestStep;
#define MAX_TEST 32
static TestStep test[MAX_TEST];
static int test_count, test_next;

int port_cinematic_enabled(void) {
    return enabled;
}

void port_cinematic_set_enabled(int on) {
    enabled = on != 0;
    start_asked = 0;
}

static int within(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

int port_cinematic_speed(void) {
    return speed;
}

void port_cinematic_set_speed(int units_per_s) {
    speed = within(units_per_s, PORT_CINEMATIC_SPEED_MIN, PORT_CINEMATIC_SPEED_MAX);
}

int port_cinematic_move_smoothing(void) {
    return move_smoothing;
}

void port_cinematic_set_move_smoothing(int hundredths) {
    move_smoothing = within(hundredths, 5, 200);
}

int port_cinematic_look_smoothing(void) {
    return look_smoothing;
}

void port_cinematic_set_look_smoothing(int hundredths) {
    look_smoothing = within(hundredths, 5, 200);
}

int port_cinematic_flying(void) {
    return flying;
}

void port_cinematic_toggle(void) {
    if (!enabled || film.on) {
        return;
    }
    if (flying) {
        end_asked = 1;
    } else {
        start_asked = 1;
        start_vblank = port_vblank_count;
    }
}

static void end(const char *why) {
    if (flying) {
        port_log("[cinematic] vblank %u flight ended: %s; the player at %d %d %d\n", port_vblank_count, why, home.eye[0],
            home.eye[1], home.eye[2]);
    }
    flying = 0;
    end_asked = 0;
    film.on = 0;
}

void port_cinematic_shot(const PortCinematicPose *to, double seconds) {
    const int follows_cut = film.on && film.is_new && (film.is_from_cut || film.seconds <= 0.0);

    if (follows_cut && film.seconds <= 0.0) {
        film.from = film.to;
    }
    film.is_from_cut = follows_cut && seconds > 0.0;
    film.on = film.is_new = 1;
    film.to = *to;
    film.at = 0.0;
    film.seconds = seconds;
}

void port_cinematic_film_end(void) {
    if (film.on) {
        end("the film is over");
    }
}

int port_cinematic_filming(void) {
    return film.on;
}

void port_cinematic_reset(const char *why) {
    end(why);
    film.on = 0;
    start_asked = 0;
    while (test_next < test_count && test[test_next].vblank <= port_vblank_count) {
        test_next++; /* (the steps before a loaded state's vblank are the run's that saved it) */
    }
}

static void place(const int eye[3], int yaw, int pitch) {
    int i;

    memset(&motion, 0, sizeof motion);
    for (i = 0; i < 3; i++) {
        motion.eye[i] = motion.whole_eye[i] = eye[i];
    }
    motion.yaw = motion.whole_yaw = yaw;
    motion.pitch = motion.whole_pitch = pitch;
    aim.target_yaw = yaw;
    aim.target_pitch = pitch;
    if (++flights == 0) {
        flights = 1;
    }
    motion.flight = flights;
}

static void start(const PortCinematicPlayer *p) {
    place(p->eye, p->yaw, p->pitch);
    flying = 1;
    end_asked = 0;
    last_vblank = port_vblank_count;
    last_fraction = port_tick_fraction();
    port_log("[cinematic] vblank %u flight from %d %d %d, area %d\n", port_vblank_count, p->eye[0], p->eye[1], p->eye[2],
        p->area);
}

static int jumped(const PortCinematicPlayer *p) {
    int i;

    for (i = 0; i < 3; i++) {
        if (abs(p->eye[i] - home.eye[i]) > PLAYER_JUMP) {
            return 1;
        }
    }
    return 0;
}

/* ends the flight where the game needs the player's view back */
static void check(const PortCinematicPlayer *p) {
    if (!flying) {
        return;
    }
    if (!enabled && !film.on) {
        end("the cheat is off");
    } else if (p->busy != NULL) {
        end(p->busy);
    } else if (p->area != home.area) {
        end("the area changed");
    } else if (jumped(p)) {
        end("the player was moved");
    }
}

static void test_steps(const PortCinematicPlayer *p) {
    while (test_next < test_count && test[test_next].vblank <= port_vblank_count) {
        const TestStep *t = &test[test_next++];

        if (t->op == TEST_END) {
            end("the test's end step");
            continue;
        }
        if (t->op == TEST_OFF) {
            port_cinematic_set_enabled(0); /* (as the menu's row: the flight ends at the next tick) */
            continue;
        }
        if (!flying && p->busy != NULL) {
            port_log("[cinematic] test: no flight: %s\n", p->busy);
            continue;
        }
        if (!flying) {
            start(p);
        }
        if (t->op == TEST_AT) {
            int eye[3] = { p->eye[0] + t->arg[0], p->eye[1] + t->arg[1], p->eye[2] + t->arg[2] };

            place(eye, t->arg[3], t->arg[4]);
        }
    }
}

/* the film's camera, `passed` seconds after the last tick's */
static void film_step(double passed) {
    double turns;

    if (film.is_new) {
        film.is_new = 0;
        if (film.seconds <= 0.0 || film.is_from_cut) {
            static const int none[3];

            place(none, 0, 0); /* (another flight: nothing is drawn between the two) */
        }
        if (!film.is_from_cut) {
            for (int i = 0; i < 3; i++) {
                film.from.eye[i] = motion.eye[i];
            }
            film.from.yaw = motion.yaw;
            film.from.pitch = motion.pitch;
        }
        turns = (film.to.yaw - film.from.yaw) / 4096.0;
        film.to.yaw -= 4096.0 * floor(turns + 0.5);
    }
    film.at += passed;
    if (film.at > film.seconds + FILM_LEFT_S) {
        end("the film was left at its last shot");
        return;
    }
    port_cinematic_shot_at(&motion, &film.from, &film.to, film.at, film.seconds);
    aim.target_yaw = motion.yaw; /* (should a flight of the cheat's go on from here) */
    aim.target_pitch = motion.pitch;
}

int port_cinematic_tick(const PortCinematicPlayer *p) {
    PortFlyInput in;
    double passed, fraction = port_tick_fraction();

    check(p);
    if (flying && end_asked) {
        home = *p;
        end("the key");
    }
    end_asked = 0;
    if (start_asked) {
        if (enabled && p->busy == NULL) {
            start_asked = 0;
            start(p);
        } else if (port_vblank_count - start_vblank > REQUEST_VBLANKS) {
            start_asked = 0;
            port_log("[cinematic] vblank %u no flight: %s\n", port_vblank_count, p->busy != NULL ? p->busy : "off");
        }
    }
    if (film.on && !flying && p->busy == NULL) {
        start(p);
    }
    home = *p;
    test_steps(p);
    if (!flying) {
        return 0;
    }
    passed = (double)(port_vblank_count - last_vblank) + fraction - last_fraction;
    last_vblank = port_vblank_count;
    last_fraction = fraction;
    passed = passed > MAX_STEP_VBLANKS ? MAX_STEP_VBLANKS : passed;
    port_controls_take_fly(&in);
    if (film.on) {
        film_step(passed / 60.0);
        if (!flying) {
            return 0;
        }
    } else {
        port_cinematic_step(&motion, &aim, &in, speed, move_smoothing / 100.0, look_smoothing / 100.0, passed / 60.0);
    }
    if (log_on) {
        port_log("[cinematic] vblank %u eye %.2f %.2f %.2f yaw %.2f pitch %.2f player %d %d %d\n", port_vblank_count,
            motion.eye[0], motion.eye[1], motion.eye[2], motion.yaw, motion.pitch, p->eye[0], p->eye[1], p->eye[2]);
    }
    return 1;
}

int port_cinematic_view(const PortCinematicPlayer *p, PortCinematicMotion *out) {
    check(p);
    home = *p;
    if (!flying) {
        return 0;
    }
    *out = motion;
    return 1;
}

/* ---- options ------------------------------------------------------------------------------------- */

static int parse_step(const char *text, TestStep *s) {
    char op[8];
    int n = 0;

    memset(s, 0, sizeof *s);
    if (sscanf(text, "%u:%7[a-z]%n", &s->vblank, op, &n) != 2) {
        return -1;
    }
    if (strcmp(op, "fly") == 0) {
        s->op = TEST_FLY;
        return 0;
    }
    if (strcmp(op, "end") == 0) {
        s->op = TEST_END;
        return 0;
    }
    if (strcmp(op, "off") == 0) {
        s->op = TEST_OFF;
        return 0;
    }
    if (strcmp(op, "at") == 0) {
        s->op = TEST_AT;
        return sscanf(text + n, ":%d:%d:%d:%d:%d", &s->arg[0], &s->arg[1], &s->arg[2], &s->arg[3], &s->arg[4]) == 5
                   ? 0 : -1;
    }
    return -1;
}

int port_cinematic_parse_option(int argc, char **argv, int *i) {
    const char *p;

    if (strcmp(argv[*i], "--cinematic-camera") == 0) {
        enabled = 1;
        return 1;
    }
    if (strcmp(argv[*i], "--cinematic-log") == 0) {
        log_on = 1;
        return 1;
    }
    if (strcmp(argv[*i], "--cinematic-test") != 0 || *i + 1 >= argc) {
        return 0;
    }
    enabled = 1;
    for (p = argv[++*i]; p != NULL && *p != 0; p = strchr(p, ','), p = p != NULL ? p + 1 : NULL) {
        if (test_count == MAX_TEST || parse_step(p, &test[test_count]) != 0) {
            fprintf(stderr, "--cinematic-test: cannot read the step at \"%s\" (at most %d steps)\n", p, MAX_TEST);
            exit(1);
        }
        test_count++;
    }
    return 1;
}

const char *port_cinematic_usage(void) {
    return "  --cinematic-camera the Cinematic Camera cheat on for this run (docs/F1_MENU.md)\n"
           "  --cinematic-log   logs the camera at every tick of a flight\n"
           "  --cinematic-test STEP[,STEP...]  flights for tests: V:fly, V:at:DX:DY:DZ:YAW:PITCH (from the player's\n"
           "                    camera), V:end, V:off (the cheat), each at the first tick in play from vblank V\n";
}
