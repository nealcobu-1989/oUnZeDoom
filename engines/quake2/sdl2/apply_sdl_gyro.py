#!/usr/bin/env python3
# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: Zlib (this script; the SDL file it changes keeps SDL's zlib licence and notice)
# apply_sdl_gyro.py SDL_DIR - motion sensors for devkitPro's SDL 2.28 Switch joystick driver, which has none
# (SWITCH_JoystickSetSensorsEnabled returns "unsupported"). Run after apply_sdl.py. Idempotent, prints ALL_OK.
# Each controller gets a gyroscope and an accelerometer (SDL_SENSOR_GYRO in rad/s, SDL_SENSOR_ACCEL in m/s^2), read
# from the six-axis sensor of the handheld console, a Pro Controller or the right Joy-Con of a pair. Games that use
# SDL's sensor API (Yamagi Quake II's gyro aiming) then work as with any other controller.
import os, sys
ROOT = sys.argv[1]
P = os.path.join(ROOT, 'src/joystick/switch/SDL_sysjoystick.c')
ok = True


def rep(old, new, tag):
    global ok
    s = open(P, encoding='utf-8', newline='').read()
    if tag in s:
        return
    if s.count(old) != 1:
        print(f'FAILED {tag} ({s.count(old)} matches)'); ok = False; return
    open(P, 'w', encoding='utf-8', newline='').write(s.replace(old, new, 1)); print('ok', tag)


rep('    HidNpadStyleTag pad_style_prev;\n} SWITCHJoystickState;\n',
    '    HidNpadStyleTag pad_style_prev;\n'
    '    /* OUNZE gyro: six-axis sensors (handheld, full key, the two Joy-Con of a pair) */\n'
    '    HidSixAxisSensorHandle six_handheld, six_fullkey, six_dual[2];\n'
    '    SDL_bool six_open, sensors_on;\n'
    '    u64 six_sample;\n'
    '} SWITCHJoystickState;\n',
    'OUNZE gyro')

rep('''static int SWITCH_JoystickSetSensorsEnabled(SDL_Joystick *joystick, SDL_bool enabled) {
    return SDL_Unsupported();
}
''', '''static int SWITCH_JoystickSetSensorsEnabled(SDL_Joystick *joystick, SDL_bool enabled) {
    /* OUNZE gyro-enable: start the six-axis sensors the first time they are wanted */
    int id = joystick->instance_id;
    if (id < 0 || id >= JOYSTICK_COUNT) {
        return SDL_Unsupported();
    }
    if (enabled && !state[id].six_open) {
        if (id == 0 && R_SUCCEEDED(hidGetSixAxisSensorHandles(&state[id].six_handheld, 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld))) {
            hidStartSixAxisSensor(state[id].six_handheld);
        }
        if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&state[id].six_fullkey, 1, (HidNpadIdType)(HidNpadIdType_No1 + id), HidNpadStyleTag_NpadFullKey))) {
            hidStartSixAxisSensor(state[id].six_fullkey);
        }
        if (R_SUCCEEDED(hidGetSixAxisSensorHandles(state[id].six_dual, 2, (HidNpadIdType)(HidNpadIdType_No1 + id), HidNpadStyleTag_NpadJoyDual))) {
            hidStartSixAxisSensor(state[id].six_dual[0]);
            hidStartSixAxisSensor(state[id].six_dual[1]);
        }
        state[id].six_open = SDL_TRUE;
    }
    state[id].sensors_on = enabled;
    return 0;
}

/* OUNZE gyro-read: the newest six-axis sample of the controller in use, in SDL's axes and units. Switch axes: x right,
 * y away from the player, z up; SDL's: x right, y up, z toward the player. Angular velocity comes in turns per second,
 * acceleration in g. */
static void SWITCH_JoystickUpdateSensors(SDL_Joystick *joystick, int index) {
    HidSixAxisSensorState st;
    HidSixAxisSensorHandle h;
    u32 style = state[index].pad_style;
    float gyro[3], accel[3];
    const float TURN = 6.283185307f, G = 9.80665f;
    if (!state[index].sensors_on) {
        return;
    }
    if (index == 0 && padIsHandheld(&state[index].pad)) {
        h = state[index].six_handheld;
    } else if (style & HidNpadStyleTag_NpadJoyDual) {
        h = state[index].six_dual[1];
    } else {
        h = state[index].six_fullkey;
    }
    if (hidGetSixAxisSensorStates(h, &st, 1) == 0 || st.sampling_number == state[index].six_sample) {
        return;
    }
    state[index].six_sample = st.sampling_number;
    gyro[0] = st.angular_velocity.x * TURN;
    gyro[1] = st.angular_velocity.z * TURN;
    gyro[2] = -st.angular_velocity.y * TURN;
    /* SDL's accelerometer shows +1 g up at rest; the console's points down. With the wrong sign, programs that find
     * "down" with it (Yamagi's gyro_space 1) turn the view the other way. */
    accel[0] = -st.acceleration.x * G;
    accel[1] = -st.acceleration.z * G;
    accel[2] = st.acceleration.y * G;
    {
        const Uint64 now_us = armTicksToNs(armGetSystemTick()) / 1000;
        SDL_PrivateJoystickSensor(joystick, SDL_SENSOR_GYRO, now_us, gyro, 3);
        SDL_PrivateJoystickSensor(joystick, SDL_SENSOR_ACCEL, now_us, accel, 3);
    }
}
''', 'OUNZE gyro-enable')

rep('''    joystick->instance_id = device_index;

    return 0;
}''', '''    joystick->instance_id = device_index;
    /* OUNZE gyro-open: every controller style has a six-axis sensor */
    SDL_PrivateJoystickAddSensor(joystick, SDL_SENSOR_GYRO, 200.0f);
    SDL_PrivateJoystickAddSensor(joystick, SDL_SENSOR_ACCEL, 200.0f);

    return 0;
}''', 'OUNZE gyro-open')

# Read the sensors on every poll, after the buttons (the end of SWITCH_JoystickUpdate).
rep('''/* Function to close a joystick after use */
static void SWITCH_JoystickClose(SDL_Joystick *joystick) {''', '''/* OUNZE gyro-poll: SWITCH_JoystickUpdate's tail, below */
static void SWITCH_JoystickUpdateAll(SDL_Joystick *joystick) {
    int index = (int) SDL_JoystickInstanceID(joystick);
    SWITCH_JoystickUpdate(joystick);
    if (index >= 0 && index < JOYSTICK_COUNT && padIsConnected(&state[index].pad)) {
        SWITCH_JoystickUpdateSensors(joystick, index);
    }
}

/* Function to close a joystick after use */
static void SWITCH_JoystickClose(SDL_Joystick *joystick) {''', 'OUNZE gyro-poll')
rep('''        SWITCH_JoystickUpdate,
        SWITCH_JoystickClose,''', '''        SWITCH_JoystickUpdateAll, /* OUNZE gyro-driver */
        SWITCH_JoystickClose,''', 'OUNZE gyro-driver')

print('ALL_OK' if ok else 'SOME_FAILED')
sys.exit(0 if ok else 1)
