/* The cinematic camera's arithmetic (port/platform/cinematic_math.c): the easing the same at any step, no turn lost,
 * forward, right and up where the view has them, the pitch's and the map's limits, and between two ticks a picture
 * camera whose speed does not jump at a tick. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <port/cinematic.h>

static int failures;

#define CHECK(x) check((x), #x, __LINE__)
static void check(int ok, const char *what, int line) {
    if (!ok) {
        fprintf(stderr, "test_cinematic.c:%d: %s\n", line, what);
        failures++;
    }
}

static int near_to(double a, double b, double by) {
    return fabs(a - b) <= by;
}

static void begin(PortCinematicMotion *m, PortCinematicAim *aim, PortFlyInput *in, double yaw, double pitch) {
    memset(m, 0, sizeof *m);
    memset(in, 0, sizeof *in);
    m->flight = 1;
    m->eye[0] = m->eye[1] = m->eye[2] = 64.0 * 4096.0;
    m->yaw = aim->target_yaw = yaw;
    m->pitch = aim->target_pitch = pitch;
}

static void run(PortCinematicMotion *m, PortCinematicAim *aim, const PortFlyInput *in, double seconds, int steps) {
    int i;

    for (i = 0; i < steps; i++) {
        port_cinematic_step(m, aim, in, 2000.0, 0.35, 0.25, seconds / steps);
    }
}

int main(void) {
    const double c = 64.0 * 4096.0;
    PortCinematicMotion m, n, last;
    PortCinematicAim aim;
    PortFlyInput in;
    double at[3], before[3], yaw, pitch, biggest = 0.0, speed_was = 0.0;
    int i, k;

    CHECK(port_cinematic_lag(0.0, 0.05) == 1.0 && port_cinematic_lag(0.35, 0.0) == 0.0);
    /* a second in one step or in twenty: the same place */
    begin(&m, &aim, &in, 0.0, 0.0);
    in.forward = 1.0;
    run(&m, &aim, &in, 1.0, 20);
    begin(&n, &aim, &in, 0.0, 0.0);
    in.forward = 1.0;
    run(&n, &aim, &in, 1.0, 1);
    CHECK(near_to(m.eye[2], n.eye[2], 1e-6) && m.eye[2] > c + 1000.0 && near_to(m.eye[0], c, 1e-6));
    /* let go: it coasts on and stops */
    in.forward = 0.0;
    run(&m, &aim, &in, 5.0, 100);
    CHECK(near_to(m.velocity[2], 0.0, 0.01) && m.eye[2] > n.eye[2] + 100.0);
    /* the heading 1024 (a quarter left): forward is -x, right is +z */
    begin(&m, &aim, &in, 1024.0, 0.0);
    in.forward = 1.0;
    run(&m, &aim, &in, 1.0, 20);
    CHECK(m.eye[0] < c - 1000.0 && near_to(m.eye[2], c, 1e-6));
    begin(&m, &aim, &in, 1024.0, 0.0);
    in.right = 1.0;
    run(&m, &aim, &in, 1.0, 20);
    CHECK(m.eye[2] > c + 1000.0 && near_to(m.eye[0], c, 1e-6));
    /* up is up (y grows down), and forward follows the pitch (+: down) */
    begin(&m, &aim, &in, 0.0, 0.0);
    in.up = 1.0;
    run(&m, &aim, &in, 1.0, 20);
    CHECK(m.eye[1] < c - 1000.0);
    begin(&m, &aim, &in, 0.0, 512.0);
    in.forward = 1.0;
    run(&m, &aim, &in, 1.0, 20);
    CHECK(m.eye[1] > c + 700.0 && near_to(m.eye[1], m.eye[2], 1e-3));
    /* fast is four times, and two keys at once are no faster than one */
    begin(&m, &aim, &in, 0.0, 0.0);
    in.forward = in.right = 1.0;
    in.fast = 1;
    run(&m, &aim, &in, 10.0, 200);
    CHECK(near_to(hypot(m.velocity[0], m.velocity[2]), 8000.0, 1.0));
    /* a turn past a whole one arrives late but whole; the pitch stops at its limit */
    begin(&m, &aim, &in, 0.0, 0.0);
    in.look_yaw = 5000.0;
    in.look_pitch = 5000.0;
    run(&m, &aim, &in, 0.05, 1);
    CHECK(m.yaw > 500.0 && m.yaw < 2000.0);
    in.look_yaw = in.look_pitch = 0.0;
    run(&m, &aim, &in, 5.0, 100);
    CHECK(near_to(m.yaw, 5000.0, 0.01) && m.pitch < 1000.0 && m.pitch > 900.0);
    /* the map's edge holds it */
    begin(&m, &aim, &in, 0.0, 0.0);
    in.forward = 1.0;
    in.fast = 1;
    run(&m, &aim, &in, 600.0, 6000);
    CHECK(m.eye[2] <= 126.0 * 4096.0 && m.velocity[2] == 0.0);

    /* pictures at 240 Hz over 20 ticks a second, turning and speeding up: from picture to picture the speed changes
     * a little at a time, at the ticks too */
    begin(&m, &aim, &in, 0.0, 0.0);
    in.forward = 1.0;
    in.turn = 1.0;
    run(&m, &aim, &in, 0.05, 1);
    memcpy(before, m.eye, sizeof before);
    for (i = 0; i < 40; i++) {
        last = m;
        run(&m, &aim, &in, 0.05, 1);
        for (k = 1; k <= 12; k++) {
            double step;

            port_cinematic_between(&last, &m, k / 12.0, at, &yaw, &pitch);
            step = hypot(at[0] - before[0], at[2] - before[2]);
            if (i > 0 || k > 1) {
                biggest = fabs(step - speed_was) > biggest ? fabs(step - speed_was) : biggest;
            }
            speed_was = step;
            memcpy(before, at, sizeof before);
        }
        CHECK(near_to(at[0], m.eye[0], 1e-9) && near_to(yaw, m.yaw, 1e-9));
    }
    CHECK(biggest < 0.15); /* (2000 units a second: 8.3 a picture) */
    /* a film's shot: it starts and ends standing, is halfway in the middle, and is there at once without a time */
    {
        const PortCinematicPose from = { { 1000.0, 2000.0, 3000.0 }, 100.0, 0.0 }, to = { { 2000.0, 1000.0, 3000.0 }, 1100.0, -200.0 };

        memset(&m, 0, sizeof m);
        port_cinematic_shot_at(&m, &from, &to, 0.0, 2.0);
        CHECK(m.eye[0] == 1000.0 && m.velocity[0] == 0.0 && m.yaw == 100.0);
        port_cinematic_shot_at(&m, &from, &to, 1.0, 2.0);
        CHECK(near_to(m.eye[0], 1500.0, 1e-9) && near_to(m.eye[1], 1500.0, 1e-9) && near_to(m.yaw, 600.0, 1e-9));
        CHECK(near_to(m.velocity[0], 750.0, 1e-9) && near_to(m.pitch, -100.0, 1e-9) && m.whole_yaw == 600);
        port_cinematic_shot_at(&m, &from, &to, 9.0, 2.0);
        CHECK(m.eye[0] == 2000.0 && m.velocity[0] == 0.0 && m.pitch == -200.0);
        port_cinematic_shot_at(&m, &from, &to, 0.0, 0.0);
        CHECK(m.eye[1] == 1000.0 && m.velocity[1] == 0.0 && m.yaw_rate == 0.0);
    }
    if (failures) {
        fprintf(stderr, "%d failure(s), the biggest change %.3f\n", failures, biggest);
        return 1;
    }
    printf("cinematic camera: ok\n");
    return 0;
}
