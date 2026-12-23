/* The cinematic camera's arithmetic (port/include/port/cinematic.h), apart from its state so that it can be tested
 * (port/platform/tests/test_cinematic.c). */
#include <math.h>

#include <port/cinematic.h>

#define UNITS_A_TURN 4096.0
#define RADIANS (2.0 * 3.14159265358979323846 / UNITS_A_TURN)
#define PITCH_LIMIT 967.0 /* 85 degrees: no camera upside down, and some way ahead stays level */
#define TURN_RATE 1400.0  /* the turn keys and the right stick: 123 degrees a second */
/* the map's 128 cells a side, less one: whole positions stay in the game's range */
#define EYE_MIN (1.0 * 4096.0)
#define EYE_MAX (126.0 * 4096.0)

double port_cinematic_lag(double tau, double seconds) {
    if (seconds <= 0.0) {
        return 0.0;
    }
    return tau < 1e-6 ? 1.0 : 1.0 - exp(-seconds / tau);
}

void port_cinematic_shot_at(PortCinematicMotion *m, const PortCinematicPose *from, const PortCinematicPose *to, double at, double seconds) {
    double u = seconds > 0.0 && at < seconds ? (at > 0.0 ? at / seconds : 0.0) : 1.0;
    double share = u * u * (3.0 - 2.0 * u);
    double rate = u < 1.0 ? 6.0 * u * (1.0 - u) / seconds : 0.0; /* the share's, a second */

    for (int i = 0; i < 3; i++) {
        double way = to->eye[i] - from->eye[i];

        m->eye[i] = from->eye[i] + way * share;
        m->velocity[i] = way * rate;
        m->whole_eye[i] = (int)floor(m->eye[i] + 0.5);
    }
    m->yaw = from->yaw + (to->yaw - from->yaw) * share;
    m->yaw_rate = (to->yaw - from->yaw) * rate;
    m->pitch = from->pitch + (to->pitch - from->pitch) * share;
    m->pitch_rate = (to->pitch - from->pitch) * rate;
    m->whole_yaw = (int)floor(m->yaw + 0.5);
    m->whole_pitch = (int)floor(m->pitch + 0.5);
}

void port_cinematic_step(PortCinematicMotion *m, PortCinematicAim *aim, const PortFlyInput *in, double speed,
    double move_tau, double look_tau, double seconds) {
    double k = port_cinematic_lag(look_tau, seconds), kv = port_cinematic_lag(move_tau, seconds);
    double sy, cy, sp, cp, want[3], len;
    int i;

    if (seconds <= 0.0) {
        return;
    }
    /* the view trails its target */
    aim->target_yaw += in->look_yaw + in->turn * TURN_RATE * seconds;
    aim->target_pitch += in->look_pitch + in->tilt * TURN_RATE * seconds;
    aim->target_pitch = aim->target_pitch > PITCH_LIMIT ? PITCH_LIMIT
                        : aim->target_pitch < -PITCH_LIMIT ? -PITCH_LIMIT : aim->target_pitch;
    m->yaw += (aim->target_yaw - m->yaw) * k;
    m->pitch += (aim->target_pitch - m->pitch) * k;
    if (look_tau < 1e-6) {
        m->yaw_rate = m->pitch_rate = 0.0;
    } else {
        m->yaw_rate = (aim->target_yaw - m->yaw) / look_tau;
        m->pitch_rate = (aim->target_pitch - m->pitch) / look_tau;
    }
    /* forward along the view (heading yaw: (-sin, cos); y and the pitch grow downwards), sideways level, up straight */
    sy = sin(m->yaw * RADIANS);
    cy = cos(m->yaw * RADIANS);
    sp = sin(m->pitch * RADIANS);
    cp = cos(m->pitch * RADIANS);
    want[0] = in->forward * -sy * cp + in->right * cy;
    want[1] = in->forward * sp - in->up;
    want[2] = in->forward * cy * cp + in->right * sy;
    len = sqrt(want[0] * want[0] + want[1] * want[1] + want[2] * want[2]);
    for (i = 0; i < 3; i++) {
        double w = (len > 1.0 ? want[i] / len : want[i]) * speed * (in->fast ? PORT_CINEMATIC_FAST : 1);
        double v0 = m->velocity[i];

        /* dv/dt = (w - v) / tau, exactly */
        m->eye[i] += w * seconds + (v0 - w) * move_tau * kv;
        m->velocity[i] = v0 + (w - v0) * kv;
        if (m->eye[i] < EYE_MIN) {
            m->eye[i] = EYE_MIN;
            m->velocity[i] = 0.0;
        } else if (m->eye[i] > EYE_MAX) {
            m->eye[i] = EYE_MAX;
            m->velocity[i] = 0.0;
        }
        m->whole_eye[i] = (int)floor(m->eye[i] + 0.5);
    }
    m->whole_yaw = (int)floor(m->yaw + 0.5);
    m->whole_pitch = (int)floor(m->pitch + 0.5);
    m->seconds = seconds;
}

static double hermite(double a, double va, double b, double vb, double seconds, double s) {
    double s2 = s * s, s3 = s2 * s;

    if (s >= 1.0) {
        return b + vb * seconds * (s - 1.0);
    }
    return (2.0 * s3 - 3.0 * s2 + 1.0) * a + (s3 - 2.0 * s2 + s) * seconds * va + (3.0 * s2 - 2.0 * s3) * b +
           (s3 - s2) * seconds * vb;
}

void port_cinematic_between(const PortCinematicMotion *a, const PortCinematicMotion *b, double s, double eye[3],
    double *yaw, double *pitch) {
    int i;

    s = s < 0.0 ? 0.0 : s;
    for (i = 0; i < 3; i++) {
        eye[i] = hermite(a->eye[i], a->velocity[i], b->eye[i], b->velocity[i], b->seconds, s);
    }
    *yaw = hermite(a->yaw, a->yaw_rate, b->yaw, b->yaw_rate, b->seconds, s);
    *pitch = hermite(a->pitch, a->pitch_rate, b->pitch, b->pitch_rate, b->seconds, s);
}
