/**
 * @file src/platform/macos/gamepad.m
 * @brief Virtual gamepad implementation for macOS.
 * @details Emulates gamepad input via keyboard and mouse events.
 */
#import "gamepad.h"

// Gamepad button bit flags (matching Moonlight/Sunshine protocol)
#define BUTTON_DPAD_UP      0x0001
#define BUTTON_DPAD_DOWN    0x0002
#define BUTTON_DPAD_LEFT    0x0004
#define BUTTON_DPAD_RIGHT   0x0008
#define BUTTON_START        0x0010
#define BUTTON_BACK         0x0020
#define BUTTON_LEFT_STICK   0x0040
#define BUTTON_RIGHT_STICK  0x0080
#define BUTTON_LB           0x0100
#define BUTTON_RB           0x0200
#define BUTTON_HOME         0x0400
#define BUTTON_A            0x1000
#define BUTTON_B            0x2000
#define BUTTON_X            0x4000
#define BUTTON_Y            0x8000

@implementation MacOSGamepad

+ (BOOL)isAvailable {
    // Keyboard/mouse emulation is always available
    return YES;
}

- (instancetype)initWithIndex:(int)index {
    self = [super init];
    if (self) {
        self.gamepadIndex = index;
        self.isConnected = YES;
        self.keyMapping = kDefaultGamepadMapping;
        self.leftStickDeadzone = 0.15f;
        self.rightStickDeadzone = 0.15f;
        self.mouseSensitivity = 15.0f;
        self.leftStickMouseEnabled = NO;
        self.rightStickMouseEnabled = YES;
        self.rightStickSensitivity = 15.0f;
        self.mouseInvertY = NO;
        self.arrowsInvertY = NO;
        self.leftStickArrowState = 0;
        self.rightStickArrowState = 0;
        self.buttonState = 0;
        self.leftStickX = 0;
        self.leftStickY = 0;
        self.rightStickX = 0;
        self.rightStickY = 0;
        self.leftTrigger = 0;
        self.rightTrigger = 0;

        self.eventSource = CGEventSourceCreate(kCGEventSourceStateHIDSystemState);

        NSLog(@"[MacOSGamepad] Gamepad %d connected (keyboard/mouse emulation mode)", index);
    }
    return self;
}

- (void)dealloc {
    if (self.eventSource) {
        CFRelease(self.eventSource);
    }
    [super dealloc];
}

- (void)disconnect {
    self.isConnected = NO;
    NSLog(@"[MacOSGamepad] Gamepad %d disconnected", self.gamepadIndex);
}

- (float)normalizeStickValue:(int16_t)value {
    // Normalize from -32768..32767 to -1.0..1.0
    return (float)value / 32767.0f;
}

- (void)pressKey:(int)keyCode {
    CGEventRef keyDown = CGEventCreateKeyboardEvent(self.eventSource, keyCode, true);
    CGEventPost(kCGHIDEventTap, keyDown);
    CFRelease(keyDown);
}

- (void)releaseKey:(int)keyCode {
    CGEventRef keyUp = CGEventCreateKeyboardEvent(self.eventSource, keyCode, false);
    CGEventPost(kCGHIDEventTap, keyUp);
    CFRelease(keyUp);
}

- (void)handleButtonChange:(uint16_t)buttonMask keyCode:(int)keyCode wasPressed:(BOOL)wasPressed isPressed:(BOOL)isPressed {
    if (keyCode < 0) return;  // "none" mapping — disabled
    if (isPressed && !wasPressed) {
        NSLog(@"[MacOSGamepad %d] Button 0x%04X pressed → keyCode %d", self.gamepadIndex, buttonMask, keyCode);
        [self pressKey:keyCode];
    } else if (!isPressed && wasPressed) {
        NSLog(@"[MacOSGamepad %d] Button 0x%04X released → keyCode %d", self.gamepadIndex, buttonMask, keyCode);
        [self releaseKey:keyCode];
    }
}

- (void)moveMouse:(float)deltaX deltaY:(float)deltaY sensitivity:(float)sensitivity {
    if (fabs(deltaX) < 0.01f && fabs(deltaY) < 0.01f) {
        return;
    }

    int dx = (int)(deltaX * sensitivity);
    int dy = (int)(deltaY * sensitivity);

    // Get current cursor position so the event moves relative to it
    CGEventRef posEvent = CGEventCreate(self.eventSource);
    CGPoint currentPos = CGEventGetLocation(posEvent);
    CFRelease(posEvent);

    CGPoint newPos = CGPointMake(currentPos.x + dx, currentPos.y + dy);

    CGEventRef moveEvent = CGEventCreateMouseEvent(
        self.eventSource,
        kCGEventMouseMoved,
        newPos,
        kCGMouseButtonLeft
    );

    // Set delta fields for apps that read relative movement
    CGEventSetIntegerValueField(moveEvent, kCGMouseEventDeltaX, dx);
    CGEventSetIntegerValueField(moveEvent, kCGMouseEventDeltaY, dy);

    CGEventPost(kCGHIDEventTap, moveEvent);
    CFRelease(moveEvent);
}

- (void)mouseButton:(CGMouseButton)button pressed:(BOOL)pressed {
    CGEventType eventType;

    if (button == kCGMouseButtonLeft) {
        eventType = pressed ? kCGEventLeftMouseDown : kCGEventLeftMouseUp;
    } else if (button == kCGMouseButtonRight) {
        eventType = pressed ? kCGEventRightMouseDown : kCGEventRightMouseUp;
    } else {
        eventType = pressed ? kCGEventOtherMouseDown : kCGEventOtherMouseUp;
    }

    // Get current mouse position
    CGEventRef posEvent = CGEventCreate(self.eventSource);
    CGPoint mousePos = CGEventGetLocation(posEvent);
    CFRelease(posEvent);

    CGEventRef clickEvent = CGEventCreateMouseEvent(
        self.eventSource,
        eventType,
        mousePos,
        button
    );

    CGEventPost(kCGHIDEventTap, clickEvent);
    CFRelease(clickEvent);
}

- (void)updateStickArrowsX:(float)x y:(float)y deadzone:(float)deadzone previousState:(uint8_t *)state {
    float ay = self.arrowsInvertY ? -y : y;
    uint8_t newState = 0;
    if (ay < -deadzone) newState |= 0x01;  // up (negative Y = stick up)
    if (ay > deadzone)  newState |= 0x02;  // down
    if (x < -deadzone) newState |= 0x04;  // left
    if (x > deadzone)  newState |= 0x08;  // right

    uint8_t changed = *state ^ newState;
    if (changed & 0x01) { if (newState & 0x01) [self pressKey:kVK_UpArrow]; else [self releaseKey:kVK_UpArrow]; }
    if (changed & 0x02) { if (newState & 0x02) [self pressKey:kVK_DownArrow]; else [self releaseKey:kVK_DownArrow]; }
    if (changed & 0x04) { if (newState & 0x04) [self pressKey:kVK_LeftArrow]; else [self releaseKey:kVK_LeftArrow]; }
    if (changed & 0x08) { if (newState & 0x08) [self pressKey:kVK_RightArrow]; else [self releaseKey:kVK_RightArrow]; }
    *state = newState;
}

- (void)updateState:(uint16_t)buttons
         leftStickX:(int16_t)lsX
         leftStickY:(int16_t)lsY
        rightStickX:(int16_t)rsX
        rightStickY:(int16_t)rsY
        leftTrigger:(uint8_t)lt
       rightTrigger:(uint8_t)rt {

    if (!self.isConnected) {
        return;
    }

    uint16_t oldButtons = self.buttonState;

    if (buttons != oldButtons) {
        NSLog(@"[MacOSGamepad %d] buttonFlags: 0x%04X → 0x%04X (changed: 0x%04X)",
              self.gamepadIndex, oldButtons, buttons, buttons ^ oldButtons);
    }

    // Handle button presses
    [self handleButtonChange:BUTTON_A keyCode:self.keyMapping.a_key
                 wasPressed:(oldButtons & BUTTON_A) isPressed:(buttons & BUTTON_A)];
    [self handleButtonChange:BUTTON_B keyCode:self.keyMapping.b_key
                 wasPressed:(oldButtons & BUTTON_B) isPressed:(buttons & BUTTON_B)];
    [self handleButtonChange:BUTTON_X keyCode:self.keyMapping.x_key
                 wasPressed:(oldButtons & BUTTON_X) isPressed:(buttons & BUTTON_X)];
    [self handleButtonChange:BUTTON_Y keyCode:self.keyMapping.y_key
                 wasPressed:(oldButtons & BUTTON_Y) isPressed:(buttons & BUTTON_Y)];
    [self handleButtonChange:BUTTON_LB keyCode:self.keyMapping.lb_key
                 wasPressed:(oldButtons & BUTTON_LB) isPressed:(buttons & BUTTON_LB)];
    [self handleButtonChange:BUTTON_RB keyCode:self.keyMapping.rb_key
                 wasPressed:(oldButtons & BUTTON_RB) isPressed:(buttons & BUTTON_RB)];
    [self handleButtonChange:BUTTON_START keyCode:self.keyMapping.start_key
                 wasPressed:(oldButtons & BUTTON_START) isPressed:(buttons & BUTTON_START)];
    [self handleButtonChange:BUTTON_BACK keyCode:self.keyMapping.back_key
                 wasPressed:(oldButtons & BUTTON_BACK) isPressed:(buttons & BUTTON_BACK)];
    [self handleButtonChange:BUTTON_LEFT_STICK keyCode:self.keyMapping.lstick_key
                 wasPressed:(oldButtons & BUTTON_LEFT_STICK) isPressed:(buttons & BUTTON_LEFT_STICK)];
    [self handleButtonChange:BUTTON_RIGHT_STICK keyCode:self.keyMapping.rstick_key
                 wasPressed:(oldButtons & BUTTON_RIGHT_STICK) isPressed:(buttons & BUTTON_RIGHT_STICK)];

    // D-pad
    [self handleButtonChange:BUTTON_DPAD_UP keyCode:self.keyMapping.dpad_up_key
                 wasPressed:(oldButtons & BUTTON_DPAD_UP) isPressed:(buttons & BUTTON_DPAD_UP)];
    [self handleButtonChange:BUTTON_DPAD_DOWN keyCode:self.keyMapping.dpad_down_key
                 wasPressed:(oldButtons & BUTTON_DPAD_DOWN) isPressed:(buttons & BUTTON_DPAD_DOWN)];
    [self handleButtonChange:BUTTON_DPAD_LEFT keyCode:self.keyMapping.dpad_left_key
                 wasPressed:(oldButtons & BUTTON_DPAD_LEFT) isPressed:(buttons & BUTTON_DPAD_LEFT)];
    [self handleButtonChange:BUTTON_DPAD_RIGHT keyCode:self.keyMapping.dpad_right_key
                 wasPressed:(oldButtons & BUTTON_DPAD_RIGHT) isPressed:(buttons & BUTTON_DPAD_RIGHT)];

    self.buttonState = buttons;

    // Handle left stick
    {
        float leftX = [self normalizeStickValue:lsX];
        float leftY = [self normalizeStickValue:lsY];

        if (self.leftStickMouseEnabled) {
            if (fabs(leftX) > self.leftStickDeadzone || fabs(leftY) > self.leftStickDeadzone) {
                if (fabs(leftX) <= self.leftStickDeadzone) leftX = 0;
                if (fabs(leftY) <= self.leftStickDeadzone) leftY = 0;
                float dy = self.mouseInvertY ? -leftY : leftY;
                [self moveMouse:leftX deltaY:dy sensitivity:self.mouseSensitivity];
            }
        } else {
            uint8_t arrowState = self.leftStickArrowState;
            [self updateStickArrowsX:leftX y:leftY deadzone:self.leftStickDeadzone previousState:&arrowState];
            self.leftStickArrowState = arrowState;
        }
    }

    // Handle right stick
    {
        float rightX = [self normalizeStickValue:rsX];
        float rightY = [self normalizeStickValue:rsY];

        if (self.rightStickMouseEnabled) {
            if (fabs(rightX) > self.rightStickDeadzone || fabs(rightY) > self.rightStickDeadzone) {
                if (fabs(rightX) <= self.rightStickDeadzone) rightX = 0;
                if (fabs(rightY) <= self.rightStickDeadzone) rightY = 0;
                float dy = self.mouseInvertY ? -rightY : rightY;
                [self moveMouse:rightX deltaY:dy sensitivity:self.rightStickSensitivity];
            }
        } else {
            uint8_t arrowState = self.rightStickArrowState;
            [self updateStickArrowsX:rightX y:rightY deadzone:self.rightStickDeadzone previousState:&arrowState];
            self.rightStickArrowState = arrowState;
        }
    }

    self.leftStickX = lsX;
    self.leftStickY = lsY;
    self.rightStickX = rsX;
    self.rightStickY = rsY;

    // Handle triggers -> configurable key mapping (threshold at 127)
    BOOL ltPressed = lt > 127;
    BOOL rtPressed = rt > 127;
    BOOL wasLtPressed = self.leftTrigger > 127;
    BOOL wasRtPressed = self.rightTrigger > 127;

    if (ltPressed != wasLtPressed && self.keyMapping.lt_key >= 0) {
        NSLog(@"[MacOSGamepad %d] Left trigger %s → keyCode %d", self.gamepadIndex, ltPressed ? "pressed" : "released", self.keyMapping.lt_key);
        if (ltPressed) [self pressKey:self.keyMapping.lt_key];
        else [self releaseKey:self.keyMapping.lt_key];
    }
    if (rtPressed != wasRtPressed && self.keyMapping.rt_key >= 0) {
        NSLog(@"[MacOSGamepad %d] Right trigger %s → keyCode %d", self.gamepadIndex, rtPressed ? "pressed" : "released", self.keyMapping.rt_key);
        if (rtPressed) [self pressKey:self.keyMapping.rt_key];
        else [self releaseKey:self.keyMapping.rt_key];
    }

    self.leftTrigger = lt;
    self.rightTrigger = rt;
}

#pragma mark - JSON Mapping

static NSDictionary<NSString *, NSNumber *> *keyNameToCodeMap(void) {
    static NSDictionary *map = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        map = @{
            // Special
            @"none" : @(-1),

            // Letters
            @"a" : @(kVK_ANSI_A), @"b" : @(kVK_ANSI_B), @"c" : @(kVK_ANSI_C),
            @"d" : @(kVK_ANSI_D), @"e" : @(kVK_ANSI_E), @"f" : @(kVK_ANSI_F),
            @"g" : @(kVK_ANSI_G), @"h" : @(kVK_ANSI_H), @"i" : @(kVK_ANSI_I),
            @"j" : @(kVK_ANSI_J), @"k" : @(kVK_ANSI_K), @"l" : @(kVK_ANSI_L),
            @"m" : @(kVK_ANSI_M), @"n" : @(kVK_ANSI_N), @"o" : @(kVK_ANSI_O),
            @"p" : @(kVK_ANSI_P), @"q" : @(kVK_ANSI_Q), @"r" : @(kVK_ANSI_R),
            @"s" : @(kVK_ANSI_S), @"t" : @(kVK_ANSI_T), @"u" : @(kVK_ANSI_U),
            @"v" : @(kVK_ANSI_V), @"w" : @(kVK_ANSI_W), @"x" : @(kVK_ANSI_X),
            @"y" : @(kVK_ANSI_Y), @"z" : @(kVK_ANSI_Z),

            // Numbers
            @"0" : @(kVK_ANSI_0), @"1" : @(kVK_ANSI_1), @"2" : @(kVK_ANSI_2),
            @"3" : @(kVK_ANSI_3), @"4" : @(kVK_ANSI_4), @"5" : @(kVK_ANSI_5),
            @"6" : @(kVK_ANSI_6), @"7" : @(kVK_ANSI_7), @"8" : @(kVK_ANSI_8),
            @"9" : @(kVK_ANSI_9),

            // Arrows
            @"up" : @(kVK_UpArrow), @"down" : @(kVK_DownArrow),
            @"left" : @(kVK_LeftArrow), @"right" : @(kVK_RightArrow),

            // Modifiers
            @"shift" : @(kVK_Shift), @"ctrl" : @(kVK_Control),
            @"alt" : @(kVK_Option), @"cmd" : @(kVK_Command),

            // Common keys
            @"space" : @(kVK_Space), @"tab" : @(kVK_Tab),
            @"escape" : @(kVK_Escape), @"return" : @(kVK_Return),
            @"delete" : @(kVK_ForwardDelete), @"backspace" : @(kVK_Delete),
            @"capslock" : @(kVK_CapsLock),
            @"home" : @(kVK_Home), @"end" : @(kVK_End),
            @"pageup" : @(kVK_PageUp), @"pagedown" : @(kVK_PageDown),

            // F-keys
            @"f1" : @(kVK_F1), @"f2" : @(kVK_F2), @"f3" : @(kVK_F3),
            @"f4" : @(kVK_F4), @"f5" : @(kVK_F5), @"f6" : @(kVK_F6),
            @"f7" : @(kVK_F7), @"f8" : @(kVK_F8), @"f9" : @(kVK_F9),
            @"f10" : @(kVK_F10), @"f11" : @(kVK_F11), @"f12" : @(kVK_F12),

            // Symbols
            @"comma" : @(kVK_ANSI_Comma), @"period" : @(kVK_ANSI_Period),
            @"slash" : @(kVK_ANSI_Slash), @"semicolon" : @(kVK_ANSI_Semicolon),
            @"quote" : @(kVK_ANSI_Quote), @"leftbracket" : @(kVK_ANSI_LeftBracket),
            @"rightbracket" : @(kVK_ANSI_RightBracket), @"backslash" : @(kVK_ANSI_Backslash),
            @"minus" : @(kVK_ANSI_Minus), @"equals" : @(kVK_ANSI_Equal),
            @"grave" : @(kVK_ANSI_Grave),
        };
    });
    return map;
}

static int resolveKeyName(NSString *name) {
    NSNumber *code = keyNameToCodeMap()[[name lowercaseString]];
    if (code) return [code intValue];
    NSLog(@"[MacOSGamepad] Unknown key name in gamepad_mapping: %@", name);
    return -1;
}

static void applyField(NSDictionary *dict, NSString *jsonKey, int *field) {
    NSString *value = dict[jsonKey];
    if (value && [value isKindOfClass:[NSString class]]) {
        *field = resolveKeyName(value);
    }
}

- (void)applyMappingFromJSON:(NSString *)json {
    if (!json || json.length == 0) return;

    NSData *data = [json dataUsingEncoding:NSUTF8StringEncoding];
    NSError *parseError = nil;
    NSDictionary *dict = [NSJSONSerialization JSONObjectWithData:data options:0 error:&parseError];

    if (parseError || ![dict isKindOfClass:[NSDictionary class]]) {
        NSLog(@"[MacOSGamepad] Failed to parse gamepad_mapping JSON: %@",
              parseError ? [parseError localizedDescription] : @"not a JSON object");
        return;
    }

    GamepadKeyMapping mapping = self.keyMapping;
    applyField(dict, @"a", &mapping.a_key);
    applyField(dict, @"b", &mapping.b_key);
    applyField(dict, @"x", &mapping.x_key);
    applyField(dict, @"y", &mapping.y_key);
    applyField(dict, @"left_bumper", &mapping.lb_key);
    applyField(dict, @"right_bumper", &mapping.rb_key);
    applyField(dict, @"back", &mapping.back_key);
    applyField(dict, @"start", &mapping.start_key);
    applyField(dict, @"left_stick", &mapping.lstick_key);
    applyField(dict, @"right_stick", &mapping.rstick_key);
    applyField(dict, @"dpad_up", &mapping.dpad_up_key);
    applyField(dict, @"dpad_down", &mapping.dpad_down_key);
    applyField(dict, @"dpad_left", &mapping.dpad_left_key);
    applyField(dict, @"dpad_right", &mapping.dpad_right_key);
    applyField(dict, @"left_trigger", &mapping.lt_key);
    applyField(dict, @"right_trigger", &mapping.rt_key);
    self.keyMapping = mapping;

    // Stick mouse settings (bool/float values)
    NSNumber *leftStickMouse = dict[@"left_stick_mouse"];
    if (leftStickMouse && [leftStickMouse isKindOfClass:[NSNumber class]]) {
        self.leftStickMouseEnabled = [leftStickMouse boolValue];
    }
    NSNumber *rightStickMouse = dict[@"right_stick_mouse"];
    if (rightStickMouse && [rightStickMouse isKindOfClass:[NSNumber class]]) {
        self.rightStickMouseEnabled = [rightStickMouse boolValue];
    }
    NSNumber *leftStickSensitivity = dict[@"left_stick_sensitivity"];
    if (leftStickSensitivity && [leftStickSensitivity isKindOfClass:[NSNumber class]]) {
        self.mouseSensitivity = [leftStickSensitivity floatValue];
    }
    NSNumber *rightStickSensitivity = dict[@"right_stick_sensitivity"];
    if (rightStickSensitivity && [rightStickSensitivity isKindOfClass:[NSNumber class]]) {
        self.rightStickSensitivity = [rightStickSensitivity floatValue];
    }
    NSNumber *mouseInvertY = dict[@"mouse_invert_y"];
    if (mouseInvertY && [mouseInvertY isKindOfClass:[NSNumber class]]) {
        self.mouseInvertY = [mouseInvertY boolValue];
    }
    NSNumber *arrowsInvertY = dict[@"arrows_invert_y"];
    if (arrowsInvertY && [arrowsInvertY isKindOfClass:[NSNumber class]]) {
        self.arrowsInvertY = [arrowsInvertY boolValue];
    }
    NSNumber *leftStickDz = dict[@"left_stick_deadzone"];
    if (leftStickDz && [leftStickDz isKindOfClass:[NSNumber class]]) {
        self.leftStickDeadzone = [leftStickDz floatValue];
    }
    NSNumber *rightStickDz = dict[@"right_stick_deadzone"];
    if (rightStickDz && [rightStickDz isKindOfClass:[NSNumber class]]) {
        self.rightStickDeadzone = [rightStickDz floatValue];
    }

    NSLog(@"[MacOSGamepad] Applied custom key mapping from JSON");
}

@end
