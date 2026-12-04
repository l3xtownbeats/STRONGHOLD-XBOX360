#ifndef STRONGHOLD_TEST_SDL3_SDL_H
#define STRONGHOLD_TEST_SDL3_SDL_H
#include <stdbool.h>
#include <stdint.h>
typedef int32_t SDL_JoystickID;
typedef struct SDL_Gamepad SDL_Gamepad;
typedef enum SDL_GamepadAxis {
    SDL_GAMEPAD_AXIS_INVALID=-1, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY,
    SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY,
    SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER
} SDL_GamepadAxis;
typedef enum SDL_GamepadButton {
    SDL_GAMEPAD_BUTTON_INVALID=-1, SDL_GAMEPAD_BUTTON_SOUTH,
    SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
    SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_GUIDE, SDL_GAMEPAD_BUTTON_START,
    SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK,
    SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
    SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN,
    SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT
} SDL_GamepadButton;
enum {
    SDL_INIT_GAMEPAD = 0x00002000u,
    SDL_EVENT_QUIT = 0x100u,
    SDL_EVENT_GAMEPAD_ADDED = 0x650u,
    SDL_EVENT_GAMEPAD_REMOVED = 0x651u,
    SDL_EVENT_GAMEPAD_BUTTON_DOWN = 0x653u
};
typedef struct {
    uint32_t type;
    union {
        struct { SDL_JoystickID which; } gdevice;
        struct { SDL_JoystickID which; SDL_GamepadButton button; } gbutton;
    };
} SDL_Event;
bool SDL_Init(uint32_t flags);
void SDL_Quit(void);
bool SDL_PollEvent(SDL_Event *event);
SDL_Gamepad *SDL_OpenGamepad(SDL_JoystickID id);
void SDL_CloseGamepad(SDL_Gamepad *gamepad);
const char *SDL_GetGamepadName(SDL_Gamepad *gamepad);
int16_t SDL_GetGamepadAxis(SDL_Gamepad *gamepad, SDL_GamepadAxis axis);
bool SDL_GetGamepadButton(SDL_Gamepad *gamepad, SDL_GamepadButton button);
SDL_JoystickID *SDL_GetGamepads(int *count);
void SDL_free(void *memory);
const char *SDL_GetError(void);
#endif
