/*Water Tank Alert System using M5CoreS3 with Grove sensor
 *Uses LVGL for UI display and buzzer for alerts */

#include <M5Unified.h>
#include <lvgl.h>
#include <time.h>
#include <Preferences.h>

#if LV_USE_TFT_ESPI
#include <TFT_eSPI.h>
#endif

// Include Japanese font - let it define its own macros
#include "NOTOSANS.c"

// Use the font variable that should be defined in NOTOSANS.c
// The font should be accessible as NOTOSANS when NOTOSANS macro is 1

#define GROVE_SENSOR_PIN 1  // Grove digital sensor input pin
#define BUZZER_PIN 3        // Built-in buzzer pin for M5CoreS3
#define SENSOR_CHECK_INTERVAL 1000        // Check sensor every 1 second (normal mode)
#define SENSOR_CHECK_INTERVAL_POWER_SAVE 10000  // Check sensor every 10 seconds (power save mode)
#define POWER_SAVE_TIMEOUT 10000              // Enter power save mode after 10 seconds of inactivity

// Forward declarations
void updateUserActivity();
void helpBtnEvent(lv_event_t * e);
void helpBackBtnEvent(lv_event_t * e);
void updateAllUITexts();
void buzzerBtnEvent(lv_event_t * e);

// Buzzer settings
bool buzzerEnabled = true;

bool tankFull = false;
bool alertActive = false;
unsigned long lastSensorCheck = 0;
unsigned long lastOverflowTime = 0;  // Timestamp of last overflow
bool hasOverflowOccurred = false;    // Track if overflow has ever occurred

// Power save mode variables
bool powerSaveMode = false;
unsigned long lastUserActivity = 0;
int normalBrightness = 128;

// Time settings
int currentHour = 12;
int currentMinute = 0;
unsigned long timeOffset = 0;  // Offset from millis() to get real time
Preferences prefs;

// Screen management
enum ScreenState { MAIN_SCREEN, TIME_SETTING_SCREEN, HELP_SCREEN };
ScreenState currentScreen = MAIN_SCREEN;

// Language settings
enum Language { ENGLISH, JAPANESE };
Language currentLanguage = ENGLISH;

// Main Screen UI Elements
lv_obj_t *currentTimeLabel;
lv_obj_t *lastOverflowLabel;
lv_obj_t *statusLabel;
lv_obj_t *tankIcon;
lv_obj_t *mainCard;
lv_obj_t *timeCard;
lv_obj_t *overflowCard;
lv_obj_t *waterTankTitleLabel; // Add reference to title label

// Full Tank Alert Popup Elements
lv_obj_t *alertPopup;
lv_obj_t *alertBg;
lv_obj_t *alertCloseBtn;
bool isAlertActive = false;
bool isBuzzerActive = false;

// Time Setting Screen UI Elements
lv_obj_t *timeSettingScreen;
lv_obj_t *hourLabel;
lv_obj_t *minuteLabel;
lv_obj_t *hourUpBtn;
lv_obj_t *hourDownBtn;
lv_obj_t *minuteUpBtn;
lv_obj_t *minuteDownBtn;
lv_obj_t *backBtn;
lv_obj_t *timeDisplayLabel;

// Language UI Elements
lv_obj_t *languageBtn;

// Test Alert Button
lv_obj_t *testAlertBtn;

// Help Button
lv_obj_t *helpBtn;

// Buzzer Toggle Button
lv_obj_t *buzzerBtn;

// Battery Display Elements
lv_obj_t *batteryCard;
lv_obj_t *batteryIcon;
lv_obj_t *batteryLabel;

// Help Screen UI Elements
lv_obj_t *helpScreen;
lv_obj_t *helpScrollView;
lv_obj_t *helpContent;
lv_obj_t *helpBackBtn;

// Multilingual text strings
struct TextStrings {
    const char* waterTank;
    const char* normal;
    const char* tankFull;
    const char* currentTime;
    const char* lastAlert;
    const char* never;
    const char* setTime;
    const char* hour;
    const char* minute;
    const char* save;
    const char* language;
    const char* close;
    const char* testAlert;
    const char* battery;
    const char* help;
    const char* helpTitle;
    const char* helpContent;
    const char* buzzer;
    const char* buzzerOn;
    const char* buzzerOff;
};

const TextStrings englishTexts = {
    "WATER TANK",
    "NORMAL", 
    "TANK FULL",
    "Current:",
    "Last Alert:",
    "Never",
    "SET TIME",
    "Hour",
    "Minute", 
    "SAVE",
    "EN/JP",
    "CLOSE",
    "TEST",
    "BATTERY",
    "HELP",
    "Water Tank Monitor Help",
    "OVERVIEW\n"
    "This system monitors water tank levels using a Grove sensor and provides alerts when the tank is full.\n\n"
    "MAIN SCREEN\n"
    "• Tank Status: Shows NORMAL (green) or TANK FULL (red)\n"
    "• Current Time: Displays current time (tap to set)\n"
    "• Last Alert: Shows when last overflow occurred\n"
    "• Battery: Shows battery level with color indicator\n\n"
    "BUTTONS\n"
    "• TEST (red): Test full tank alert\n"
    "• BATTERY: Shows current battery level\n"
    "• EN/JP: Switch between English and Japanese\n"
    "• HELP: Show this help screen\n\n"
    "ALERTS\n"
    "When tank is full:\n"
    "• Red popup appears with warning icon\n"
    "• Continuous beep sound plays\n"
    "• Tap CLOSE button to stop alert\n\n"
    "TIME SETTING\n"
    "• Tap time display to enter setting mode\n"
    "• Use + and - buttons to adjust hours and minutes\n"
    "• Tap SAVE to confirm changes\n\n"
    "POWER SAVE\n"
    "• Screen dims after 10 seconds of inactivity\n"
    "• Sensor polling reduced to save battery\n"
    "• Touch screen to wake up\n\n"
    "SENSOR\n"
    "• Connect Grove digital sensor to Pin 1\n"
    "• HIGH signal = tank full\n"
    "• LOW signal = tank normal\n"
    "• Checked every 1 second (normal) or 10 seconds (power save)",
    "BUZZER",
    "ON",
    "OFF"
};

const TextStrings japaneseTexts = {
    "水タンク",
    "正常",
    "満水警告", 
    "現在時刻:",
    "最後の警告:",
    "なし",
    "時刻設定",
    "時",
    "分",
    "保存",
    "EN/JP",
    "閉じる",
    "テスト",
    "バッテリー",
    "ヘルプ",
    "水タンク監視システム ヘルプ",
    "概要\n"
    "このシステムはGroveセンサーを使用して水タンクの水位を監視し、満水時にアラートを提供します。\n\n"
    "メイン画面\n"
    "• タンク状態: 正常（緑）または満水（赤）を表示\n"
    "• 現在時刻: 現在時刻を表示（タップで設定）\n"
    "• 最後の警告: 最後に満水になった時刻を表示\n"
    "• バッテリー: バッテリー残量を色付きで表示\n\n"
    "ボタン\n"
    "• テスト（赤）: 満水アラートをテスト\n"
    "• バッテリー: 現在のバッテリー残量を表示\n"
    "• EN/JP: 英語と日本語の切り替え\n"
    "• ヘルプ: このヘルプ画面を表示\n\n"
    "アラート\n"
    "タンクが満水の時:\n"
    "• 警告アイコン付きの赤いポップアップが表示\n"
    "• 連続ビープ音が鳴る\n"
    "• 閉じるボタンをタップしてアラート停止\n\n"
    "時刻設定\n"
    "• 時刻表示をタップして設定モードに入る\n"
    "• +と-ボタンで時と分を調整\n"
    "• 保存をタップして変更を確定\n\n"
    "省電力モード\n"
    "• 10秒間操作がないと画面が暗くなる\n"
    "• センサーポーリングを減らしてバッテリー節約\n"
    "• 画面をタッチしてウェイクアップ\n\n"
    "センサー\n"
    "• Grove デジタルセンサーをピン1に接続\n"
    "• HIGH信号 = タンク満水\n"
    "• LOW信号 = タンク正常\n"
    "• 1秒ごと（通常）または10秒ごと（省電力）にチェック",
    "ブザー",
    "オン",
    "オフ"
};

/*To use the built-in examples and demos of LVGL uncomment the includes below respectively.
 *You also need to copy `lvgl/examples` to `lvgl/src/examples`. Similarly for the demos `lvgl/demos` to `lvgl/src/demos`.
 *Note that the `lv_examples` library is for LVGL v7 and you shouldn't install it for this version (since LVGL v8)
 *as the examples and demos are now part of the main LVGL library. */

//#include <examples/lv_examples.h>
//#include <demos/lv_demos.h>

/*Set to your screen resolution and rotation*/
#define TFT_HOR_RES   320
#define TFT_VER_RES   240
#define TFT_ROTATION  LV_DISPLAY_ROTATION_0

/*LVGL draw into this buffer, 1/10 screen size usually works well. The size is in bytes*/
/*Use 32-bit color depth (XRGB8888) for M5CoreS3 - recommended for LVGL 9*/
#define DRAW_BUF_SIZE (TFT_HOR_RES * TFT_VER_RES / 10 * 4)  // 4 bytes per pixel for XRGB8888
uint32_t draw_buf[DRAW_BUF_SIZE / 4];

#if LV_USE_LOG != 0
void my_print( lv_log_level_t level, const char * buf )
{
    LV_UNUSED(level);
    Serial.println(buf);
    Serial.flush();
}
#endif

/* LVGL calls it when a rendered image needs to copied to the display*/
void my_disp_flush( lv_display_t *disp, const lv_area_t *area, uint8_t * px_map)
{
    uint32_t w = lv_area_get_width(area);
    uint32_t h = lv_area_get_height(area);

    // Convert LVGL 32-bit ARGB to M5GFX compatible format
    uint32_t* src = (uint32_t*)px_map;
    
    // Use setAddrWindow and writeColor for direct pixel writing
    M5.Display.startWrite();
    M5.Display.setAddrWindow(area->x1, area->y1, w, h);
    
    // Write pixels one by one to avoid type issues
    for(uint32_t i = 0; i < w * h; i++) {
        uint32_t color = src[i];
        // Extract RGB from ARGB8888 and convert to RGB565
        uint16_t r = (color >> 16) & 0xFF;
        uint16_t g = (color >> 8) & 0xFF;
        uint16_t b = color & 0xFF;
        
        // Convert to RGB565
        uint16_t rgb565 = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
        M5.Display.writeColor(rgb565, 1);
    }
    
    M5.Display.endWrite();

    /*Call it to tell LVGL you are ready*/
    lv_display_flush_ready(disp);
}

// Function to get appropriate font based on language
const lv_font_t* getCurrentFont() {
    extern const lv_font_t noto_sans_font;
    // Japanese font with Montserrat fallback for English/numbers, or just Montserrat for English mode
    return (currentLanguage == JAPANESE) ? &noto_sans_font : &lv_font_montserrat_14;
}

// Function to update font for a label based on current language
void setLabelFont(lv_obj_t* label) {
    lv_obj_set_style_text_font(label, getCurrentFont(), 0);
}

/*Read the touchpad*/
void my_touchpad_read( lv_indev_t * indev, lv_indev_data_t * data )
{
    lgfx::touch_point_t tp[1];
    uint8_t nums = M5.Display.getTouchRaw(tp, 1);
    
    if(nums == 0) {
        data->state = LV_INDEV_STATE_RELEASED;
    } else {
        data->state = LV_INDEV_STATE_PRESSED;
        data->point.x = tp[0].x;
        data->point.y = tp[0].y;
        
        // Update user activity on touch
        updateUserActivity();
    }
}

/*use Arduinos millis() as tick source*/
static uint32_t my_tick(void)
{
    return millis();
}

void readGroveeSensor() {
    // Use different check interval based on power save mode
    unsigned long checkInterval = powerSaveMode ? SENSOR_CHECK_INTERVAL_POWER_SAVE : SENSOR_CHECK_INTERVAL;
    
    if (millis() - lastSensorCheck >= checkInterval) {
        lastSensorCheck = millis();
        
        // Read digital sensor (HIGH = tank full, LOW = tank not full)
        bool currentTankState = digitalRead(GROVE_SENSOR_PIN);
        
        if (currentTankState != tankFull) {
            tankFull = currentTankState;
            
            if (tankFull) {
                alertActive = true;
                lastOverflowTime = millis();
                hasOverflowOccurred = true;
                Serial.println("ALERT: Water tank is full!");
                
                // Exit power save mode on tank full detection
                if (powerSaveMode) {
                    exitPowerSaveMode();
                }
                
                // Show full tank alert popup
                showFullTankAlert();
                
                // Update last overflow time
                updateLastOverflowTime();
            } else {
                alertActive = false;
                Serial.println("Water tank level normal");
            }
            
            updateUI();
        }
    }
}

String formatTime(unsigned long timestamp) {
    if (timestamp == 0) return "Never";
    
    unsigned long seconds = timestamp / 1000;
    unsigned long minutes = seconds / 60;
    unsigned long hours = minutes / 60;
    
    seconds = seconds % 60;
    minutes = minutes % 60;
    hours = hours % 24;
    
    char timeStr[20];
    sprintf(timeStr, "%02lu:%02lu:%02lu", hours, minutes, seconds);
    return String(timeStr);
}

String getCurrentTime() {
    unsigned long currentMillis = millis() + timeOffset;
    unsigned long totalMinutes = (currentMillis / 1000) / 60;
    
    int hours = (totalMinutes / 60) % 24;
    int minutes = totalMinutes % 60;
    
    char timeStr[10];
    sprintf(timeStr, "%02d:%02d", hours, minutes);
    return String(timeStr);
}

void saveTimeSettings() {
    prefs.begin("time-settings", false);
    prefs.putInt("hour", currentHour);
    prefs.putInt("minute", currentMinute);
    prefs.putULong("offset", timeOffset);
    prefs.end();
}

void loadTimeSettings() {
    prefs.begin("time-settings", true);
    currentHour = prefs.getInt("hour", 12);
    currentMinute = prefs.getInt("minute", 0);
    timeOffset = prefs.getULong("offset", 0);
    currentLanguage = (Language)prefs.getInt("language", ENGLISH);
    buzzerEnabled = prefs.getBool("buzzer", true);
    prefs.end();
}

void saveLanguageSettings() {
    prefs.begin("time-settings", false);
    prefs.putInt("language", (int)currentLanguage);
    prefs.end();
}


const TextStrings* getCurrentTexts() {
    return (currentLanguage == ENGLISH) ? &englishTexts : &japaneseTexts;
}

void updateTimeDisplay() {
    const TextStrings* texts = getCurrentTexts();
    
    if (currentScreen == MAIN_SCREEN) {
        // Update current time with real time
        String currentTime = getCurrentTime();
        String timeText = String(texts->currentTime) + " " + currentTime;
        lv_label_set_text(currentTimeLabel, timeText.c_str());
        
        // Update last overflow time
        if (hasOverflowOccurred) {
            String overflowTime = formatTime(lastOverflowTime);
            String alertText = String(texts->lastAlert) + " " + overflowTime;
            lv_label_set_text(lastOverflowLabel, alertText.c_str());
        } else {
            String neverText = String(texts->lastAlert) + " " + texts->never;
            lv_label_set_text(lastOverflowLabel, neverText.c_str());
        }
    } else if (currentScreen == TIME_SETTING_SCREEN) {
        // Update time setting display
        char timeStr[10];
        sprintf(timeStr, "%02d:%02d", currentHour, currentMinute);
        lv_label_set_text(timeDisplayLabel, timeStr);
    }
}

// Button event handlers
void hourUpEvent(lv_event_t * e) {
    currentHour = (currentHour + 1) % 24;
    updateTimeDisplay();
}

void hourDownEvent(lv_event_t * e) {
    currentHour = (currentHour - 1 + 24) % 24;
    updateTimeDisplay();
}

void minuteUpEvent(lv_event_t * e) {
    currentMinute = (currentMinute + 1) % 60;
    updateTimeDisplay();
}

void minuteDownEvent(lv_event_t * e) {
    currentMinute = (currentMinute - 1 + 60) % 60;
    updateTimeDisplay();
}

void backBtnEvent(lv_event_t * e) {
    // Calculate new time offset based on current settings
    unsigned long currentMillis = millis();
    unsigned long setTimeMillis = ((unsigned long)currentHour * 60 + currentMinute) * 60 * 1000;
    timeOffset = setTimeMillis - currentMillis;
    
    saveTimeSettings();
    
    // Switch back to main screen
    currentScreen = MAIN_SCREEN;
    lv_obj_add_flag(timeSettingScreen, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(mainCard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(timeCard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(overflowCard, LV_OBJ_FLAG_HIDDEN);
    
    updateUI();
}

void timeCardTouchEvent(lv_event_t * e) {
    // Switch to time setting screen
    currentScreen = TIME_SETTING_SCREEN;
    lv_obj_add_flag(mainCard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(timeCard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(overflowCard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(timeSettingScreen, LV_OBJ_FLAG_HIDDEN);
    
    updateTimeDisplay();
}

void handleBuzzerAlert() {
    // Buzzer control is now handled by the popup system
    // Keep existing logic for compatibility but only when popup is not active and buzzer is enabled
    if (!isAlertActive && alertActive && tankFull && buzzerEnabled) {
        // Beep pattern: 500ms on, 500ms off (only when popup is not showing)
        static unsigned long lastBeep = 0;
        static bool beepState = false;
        
        if (millis() - lastBeep >= 500) {
            lastBeep = millis();
            beepState = !beepState;
            
            if (beepState) {
                M5.Speaker.tone(1000, 250); // Short beep
            } else {
                M5.Speaker.stop();
            }
        }
    } else if (!isBuzzerActive) {
        // Stop buzzer when not controlled by popup
        M5.Speaker.stop();
    }
}

void updateUI() {
    const TextStrings* texts = getCurrentTexts();
    
    // Update status - now using LVGL labels properly
    if (tankFull) {
        lv_label_set_text(statusLabel, texts->tankFull);
        lv_obj_set_style_text_color(statusLabel, lv_color_hex(0xFF453A), 0); // Apple Red
        lv_obj_set_style_bg_color(mainCard, lv_color_hex(0x2C1810), 0); // Dark red background
        lv_obj_set_style_bg_color(tankIcon, lv_color_hex(0xFF453A), 0);
    } else {
        lv_label_set_text(statusLabel, texts->normal);
        lv_obj_set_style_text_color(statusLabel, lv_color_hex(0x34C759), 0); // Apple Green
        lv_obj_set_style_bg_color(mainCard, lv_color_hex(0x1C1C1E), 0); // Dark gray background
        lv_obj_set_style_bg_color(tankIcon, lv_color_hex(0x34C759), 0);
    }
    
    // Update time displays
    updateTimeDisplay();
}

void languageBtnEvent(lv_event_t * e) {
    // Toggle language
    currentLanguage = (currentLanguage == ENGLISH) ? JAPANESE : ENGLISH;
    saveLanguageSettings();
    
    // Update all UI text through proper LVGL methods
    updateAllUITexts();
}

// Alert popup close button event
void alertCloseBtnEvent(lv_event_t * e) {
    if (isAlertActive) {
        // Stop buzzer
        M5.Speaker.stop();
        isBuzzerActive = false;
        
        // Hide popup and background
        lv_obj_add_flag(alertBg, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(alertPopup, LV_OBJ_FLAG_HIDDEN);
        isAlertActive = false;
    }
}

// Create full tank alert popup
void createAlertPopup() {
    const TextStrings* texts = getCurrentTexts();
    
    // Create modal background
    alertBg = lv_obj_create(lv_screen_active());
    lv_obj_set_size(alertBg, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(alertBg, 0, 0);
    lv_obj_set_style_bg_color(alertBg, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(alertBg, 150, 0); // Semi-transparent black
    lv_obj_add_flag(alertBg, LV_OBJ_FLAG_CLICKABLE);
    
    // Create popup container
    alertPopup = lv_obj_create(alertBg);
    lv_obj_set_size(alertPopup, 250, 150);
    lv_obj_center(alertPopup);
    lv_obj_set_style_bg_color(alertPopup, lv_color_hex(0xFF3B30), 0); // Red background
    lv_obj_set_style_border_width(alertPopup, 2, 0);
    lv_obj_set_style_border_color(alertPopup, lv_color_hex(0xFF6B60), 0);
    lv_obj_set_style_radius(alertPopup, 15, 0);
    lv_obj_set_style_shadow_width(alertPopup, 20, 0);
    lv_obj_set_style_shadow_color(alertPopup, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_opa(alertPopup, 50, 0);
    
    // Alert title
    lv_obj_t *titleLabel = lv_label_create(alertPopup);
    lv_label_set_text(titleLabel, "⚠️");
    lv_obj_set_style_text_font(titleLabel, &lv_font_montserrat_14, 0);
    lv_obj_align(titleLabel, LV_ALIGN_TOP_MID, 0, 10);
    lv_obj_set_style_text_color(titleLabel, lv_color_hex(0xFFFFFF), 0);
    
    // Alert message
    lv_obj_t *messageLabel = lv_label_create(alertPopup);
    lv_label_set_text(messageLabel, texts->tankFull);
    setLabelFont(messageLabel);
    lv_obj_align(messageLabel, LV_ALIGN_CENTER, 0, -10);
    lv_obj_set_style_text_color(messageLabel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_align(messageLabel, LV_TEXT_ALIGN_CENTER, 0);
    
    // Close button
    alertCloseBtn = lv_button_create(alertPopup);
    lv_obj_set_size(alertCloseBtn, 100, 35);
    lv_obj_align(alertCloseBtn, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_set_style_bg_color(alertCloseBtn, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_radius(alertCloseBtn, 8, 0);
    lv_obj_add_event_cb(alertCloseBtn, alertCloseBtnEvent, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *closeBtnLabel = lv_label_create(alertCloseBtn);
    lv_label_set_text(closeBtnLabel, texts->close);
    setLabelFont(closeBtnLabel);
    lv_obj_center(closeBtnLabel);
    lv_obj_set_style_text_color(closeBtnLabel, lv_color_hex(0x000000), 0);
    
    // Initially hide the popup
    lv_obj_add_flag(alertBg, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(alertPopup, LV_OBJ_FLAG_HIDDEN);
}

// Show full tank alert
void showFullTankAlert() {
    if (!isAlertActive) {
        // Start continuous buzzer only if enabled
        if (buzzerEnabled) {
            M5.Speaker.tone(1000, 0); // 1000Hz continuous tone
            isBuzzerActive = true;
        }
        
        // Show popup
        lv_obj_remove_flag(alertBg, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(alertPopup, LV_OBJ_FLAG_HIDDEN);
        isAlertActive = true;
        
        // Update text for current language
        const TextStrings* texts = getCurrentTexts();
        lv_obj_t *messageLabel = lv_obj_get_child(alertPopup, 1);
        lv_label_set_text(messageLabel, texts->tankFull);
        setLabelFont(messageLabel);
        
        lv_obj_t *closeBtnLabel = lv_obj_get_child(lv_obj_get_child(alertPopup, 2), 0);
        lv_label_set_text(closeBtnLabel, texts->close);
        setLabelFont(closeBtnLabel);
    }
}

// Test alert button event
void testAlertBtnEvent(lv_event_t * e) {
    showFullTankAlert();
}

void updateAllUITexts() {
    const TextStrings* texts = getCurrentTexts();
    
    if (currentScreen == MAIN_SCREEN) {
        // Update main screen labels with proper references and fonts
        lv_label_set_text(waterTankTitleLabel, texts->waterTank);
        setLabelFont(waterTankTitleLabel);
        
        setLabelFont(statusLabel);
        setLabelFont(currentTimeLabel);
        setLabelFont(lastOverflowLabel);
        
        // Update language button
        lv_obj_t* langLabel = lv_obj_get_child(languageBtn, 0);
        lv_label_set_text(langLabel, texts->language);
        setLabelFont(langLabel);
        
        // Update test alert button
        lv_obj_t* testLabel = lv_obj_get_child(testAlertBtn, 0);
        lv_label_set_text(testLabel, texts->testAlert);
        setLabelFont(testLabel);
        
        // Update help button
        lv_obj_t* helpLabel = lv_obj_get_child(helpBtn, 0);
        lv_label_set_text(helpLabel, texts->help);
        setLabelFont(helpLabel);
        
        // Update buzzer button
        lv_obj_t* buzzerLabel = lv_obj_get_child(buzzerBtn, 0);
        lv_label_set_text(buzzerLabel, buzzerEnabled ? texts->buzzerOn : texts->buzzerOff);
        setLabelFont(buzzerLabel);
        
        updateUI(); // This will update status and time displays with new language
        
    } else if (currentScreen == TIME_SETTING_SCREEN) {
        // Update time setting screen labels with fonts
        lv_obj_t* settingTitle = lv_obj_get_child(timeSettingScreen, 0);
        lv_label_set_text(settingTitle, texts->setTime);
        setLabelFont(settingTitle);
        
        lv_label_set_text(hourLabel, texts->hour);
        setLabelFont(hourLabel);
        
        lv_label_set_text(minuteLabel, texts->minute);
        setLabelFont(minuteLabel);
        
        lv_obj_t* saveLabel = lv_obj_get_child(backBtn, 0);
        lv_label_set_text(saveLabel, texts->save);
        setLabelFont(saveLabel);
        
        setLabelFont(timeDisplayLabel);
        
        updateTimeDisplay();
    } else if (currentScreen == HELP_SCREEN) {
        // Update help screen labels with fonts
        lv_obj_t* helpTitleLabel = lv_obj_get_child(helpScreen, 0);
        lv_label_set_text(helpTitleLabel, texts->helpTitle);
        setLabelFont(helpTitleLabel);
        
        lv_label_set_text(helpContent, texts->helpContent);
        setLabelFont(helpContent);
    }
}

// Help Button Event
void helpBtnEvent(lv_event_t * e) {
    // Update user activity
    updateUserActivity();
    
    // Switch to help screen
    currentScreen = HELP_SCREEN;
    
    // Hide main screen elements
    lv_obj_add_flag(mainCard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(timeCard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(overflowCard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(batteryCard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(languageBtn, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(testAlertBtn, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(helpBtn, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(buzzerBtn, LV_OBJ_FLAG_HIDDEN);
    
    // Show help screen
    lv_obj_clear_flag(helpScreen, LV_OBJ_FLAG_HIDDEN);
    
    // Update help screen text for current language
    updateAllUITexts();
}

// Help Back Button Event
void helpBackBtnEvent(lv_event_t * e) {
    // Update user activity
    updateUserActivity();
    
    // Switch back to main screen
    currentScreen = MAIN_SCREEN;
    
    // Hide help screen
    lv_obj_add_flag(helpScreen, LV_OBJ_FLAG_HIDDEN);
    
    // Show main screen elements
    lv_obj_clear_flag(mainCard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(timeCard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(overflowCard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(batteryCard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(languageBtn, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(testAlertBtn, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(helpBtn, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(buzzerBtn, LV_OBJ_FLAG_HIDDEN);
}

// Buzzer toggle button event
void buzzerBtnEvent(lv_event_t * e) {
    // Update user activity
    updateUserActivity();
    
    // Toggle buzzer state
    buzzerEnabled = !buzzerEnabled;
    
    // Update button appearance
    const TextStrings* texts = getCurrentTexts();
    lv_obj_t* buzzerLabel = lv_obj_get_child(buzzerBtn, 0);
    lv_label_set_text(buzzerLabel, buzzerEnabled ? texts->buzzerOn : texts->buzzerOff);
    setLabelFont(buzzerLabel);
    
    // Update button color
    lv_obj_set_style_bg_color(buzzerBtn, buzzerEnabled ? lv_color_hex(0x34C759) : lv_color_hex(0x8E8E93), 0);
    
    // Save buzzer setting to preferences
    Preferences prefs;
    prefs.begin("time-settings", false);
    prefs.putBool("buzzer", buzzerEnabled);
    prefs.end();
}

void setup()
{
    // Initialize M5CoreS3
    M5.begin();
    
    // Load saved time settings
    loadTimeSettings();
    
    // Initialize Display with proper settings
    M5.Display.setBrightness(128);
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setColorDepth(16); // Use RGB565 for M5GFX compatibility
    
    String LVGL_Arduino = "Water Tank Alert System ";
    LVGL_Arduino += String('V') + lv_version_major() + "." + lv_version_minor() + "." + lv_version_patch();

    Serial.begin( 115200 );
    Serial.println( LVGL_Arduino );
    Serial.println("Initializing M5CoreS3 display with time setting functionality...");
    
    // Initialize pins
    pinMode(GROVE_SENSOR_PIN, INPUT);
    
    // Initialize M5CoreS3 Speaker for buzzer alerts
    M5.Speaker.begin();

    lv_init();

    /*Set a tick source so that LVGL will know how much time elapsed. */
    lv_tick_set_cb(my_tick);

    /* register print function for debugging */
#if LV_USE_LOG != 0
    lv_log_register_print_cb( my_print );
#endif

    // Create display for M5CoreS3 with 32-bit color format
    lv_display_t * disp = lv_display_create(TFT_HOR_RES, TFT_VER_RES);
    lv_display_set_flush_cb(disp, my_disp_flush);
    lv_display_set_buffers(disp, draw_buf, NULL, sizeof(draw_buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
    
    // Set 32-bit color format (XRGB8888) - recommended for LVGL 9
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_ARGB8888);

    /*Initialize the (dummy) input device driver*/
    lv_indev_t * indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER); /*Touchpad should have POINTER type*/
    lv_indev_set_read_cb(indev, my_touchpad_read);

    // Set dark background like Apple Watch
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(0x000000), 0);
    
    // Create main status card (Apple Watch style)
    mainCard = lv_obj_create(lv_screen_active());
    lv_obj_set_size(mainCard, 280, 120);
    lv_obj_align(mainCard, LV_ALIGN_CENTER, 0, -30);
    lv_obj_set_style_bg_color(mainCard, lv_color_hex(0x1C1C1E), 0);
    lv_obj_set_style_border_width(mainCard, 0, 0);
    lv_obj_set_style_radius(mainCard, 20, 0);
    lv_obj_set_style_shadow_width(mainCard, 10, 0);
    lv_obj_set_style_shadow_color(mainCard, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_opa(mainCard, 100, 0);

    // Tank icon (circular Apple Watch style)
    tankIcon = lv_obj_create(mainCard);
    lv_obj_set_size(tankIcon, 60, 60);
    lv_obj_align(tankIcon, LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_set_style_bg_color(tankIcon, lv_color_hex(0x30D158), 0); // Apple Green
    lv_obj_set_style_border_width(tankIcon, 0, 0);
    lv_obj_set_style_radius(tankIcon, 30, 0); // Make it circular
    lv_obj_set_style_shadow_width(tankIcon, 5, 0);
    lv_obj_set_style_shadow_color(tankIcon, lv_color_hex(0x000000), 0);

    // Get text strings for initialization
    const TextStrings* texts = getCurrentTexts();
    
    // Status label (Apple Watch typography)
    statusLabel = lv_label_create(mainCard);
    lv_label_set_text(statusLabel, texts->normal);
    setLabelFont(statusLabel);
    lv_obj_set_style_text_color(statusLabel, lv_color_hex(0x34C759), 0);
    lv_obj_align(statusLabel, LV_ALIGN_RIGHT_MID, -20, -15);
    
    // Water Tank title
    waterTankTitleLabel = lv_label_create(mainCard);
    lv_label_set_text(waterTankTitleLabel, texts->waterTank);
    setLabelFont(waterTankTitleLabel);
    lv_obj_set_style_text_color(waterTankTitleLabel, lv_color_hex(0x8E8E93), 0);
    lv_obj_align(waterTankTitleLabel, LV_ALIGN_RIGHT_MID, -20, 15);

    // Time card
    timeCard = lv_obj_create(lv_screen_active());
    lv_obj_set_size(timeCard, 280, 50);
    lv_obj_align(timeCard, LV_ALIGN_BOTTOM_MID, 0, -60);
    lv_obj_set_style_bg_color(timeCard, lv_color_hex(0x1C1C1E), 0);
    lv_obj_set_style_border_width(timeCard, 0, 0);
    lv_obj_set_style_radius(timeCard, 15, 0);
    lv_obj_set_style_shadow_width(timeCard, 5, 0);
    lv_obj_set_style_shadow_color(timeCard, lv_color_hex(0x000000), 0);

    // Current time label
    currentTimeLabel = lv_label_create(timeCard);
    String timeText = String(texts->currentTime) + " 00:00";
    lv_label_set_text(currentTimeLabel, timeText.c_str());
    setLabelFont(currentTimeLabel);
    lv_obj_set_style_text_color(currentTimeLabel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(currentTimeLabel, LV_ALIGN_CENTER, 0, 0);
    
    // Add touch event to time card for navigation to settings
    lv_obj_add_event_cb(timeCard, timeCardTouchEvent, LV_EVENT_CLICKED, NULL);

    // Language toggle button
    languageBtn = lv_btn_create(lv_screen_active());
    lv_obj_set_size(languageBtn, 60, 30);
    lv_obj_align(languageBtn, LV_ALIGN_TOP_RIGHT, -10, 10);
    lv_obj_set_style_bg_color(languageBtn, lv_color_hex(0x007AFF), 0);
    lv_obj_set_style_radius(languageBtn, 15, 0);
    lv_obj_add_event_cb(languageBtn, languageBtnEvent, LV_EVENT_CLICKED, NULL);
    lv_obj_t *langLabel = lv_label_create(languageBtn);
    lv_label_set_text(langLabel, texts->language);
    lv_obj_center(langLabel);
    lv_obj_set_style_text_color(langLabel, lv_color_hex(0xFFFFFF), 0);

    // Test alert button
    testAlertBtn = lv_btn_create(lv_screen_active());
    lv_obj_set_size(testAlertBtn, 60, 30);
    lv_obj_align(testAlertBtn, LV_ALIGN_TOP_LEFT, 10, 10);
    lv_obj_set_style_bg_color(testAlertBtn, lv_color_hex(0xFF3B30), 0); // Red color
    lv_obj_set_style_radius(testAlertBtn, 15, 0);
    lv_obj_add_event_cb(testAlertBtn, testAlertBtnEvent, LV_EVENT_CLICKED, NULL);
    lv_obj_t *testLabel = lv_label_create(testAlertBtn);
    lv_label_set_text(testLabel, texts->testAlert);
    setLabelFont(testLabel);
    lv_obj_center(testLabel);
    lv_obj_set_style_text_color(testLabel, lv_color_hex(0xFFFFFF), 0);

    // Battery card
    batteryCard = lv_obj_create(lv_screen_active());
    lv_obj_set_size(batteryCard, 100, 40);
    lv_obj_align(batteryCard, LV_ALIGN_TOP_MID, 0, 10);
    lv_obj_set_style_bg_color(batteryCard, lv_color_hex(0x1C1C1E), 0);
    lv_obj_set_style_border_width(batteryCard, 0, 0);
    lv_obj_set_style_radius(batteryCard, 15, 0);
    lv_obj_set_style_shadow_width(batteryCard, 5, 0);
    lv_obj_set_style_shadow_color(batteryCard, lv_color_hex(0x000000), 0);

    // Battery icon (rectangular battery shape)
    batteryIcon = lv_obj_create(batteryCard);
    lv_obj_set_size(batteryIcon, 20, 12);
    lv_obj_align(batteryIcon, LV_ALIGN_LEFT_MID, 10, 0);
    lv_obj_set_style_bg_color(batteryIcon, lv_color_hex(0x34C759), 0); // Green by default
    lv_obj_set_style_border_width(batteryIcon, 1, 0);
    lv_obj_set_style_border_color(batteryIcon, lv_color_hex(0x8E8E93), 0);
    lv_obj_set_style_radius(batteryIcon, 3, 0);

    // Battery percentage label
    batteryLabel = lv_label_create(batteryCard);
    lv_label_set_text(batteryLabel, "100%");
    setLabelFont(batteryLabel);
    lv_obj_align(batteryLabel, LV_ALIGN_RIGHT_MID, -10, 0);
    lv_obj_set_style_text_color(batteryLabel, lv_color_hex(0xFFFFFF), 0);

    // Help button - position adjusted to not overlap with overflow card
    helpBtn = lv_btn_create(lv_screen_active());
    lv_obj_set_size(helpBtn, 50, 25);
    lv_obj_align(helpBtn, LV_ALIGN_BOTTOM_LEFT, 10, -65);
    lv_obj_set_style_bg_color(helpBtn, lv_color_hex(0x32D74B), 0); // Green color
    lv_obj_set_style_radius(helpBtn, 12, 0);
    lv_obj_add_event_cb(helpBtn, helpBtnEvent, LV_EVENT_CLICKED, NULL);
    lv_obj_t *helpLabel = lv_label_create(helpBtn);
    lv_label_set_text(helpLabel, texts->help);
    setLabelFont(helpLabel);
    lv_obj_center(helpLabel);
    lv_obj_set_style_text_color(helpLabel, lv_color_hex(0xFFFFFF), 0);

    // Buzzer toggle button
    buzzerBtn = lv_btn_create(lv_screen_active());
    lv_obj_set_size(buzzerBtn, 60, 25);
    lv_obj_align(buzzerBtn, LV_ALIGN_BOTTOM_RIGHT, -10, -65);
    lv_obj_set_style_bg_color(buzzerBtn, buzzerEnabled ? lv_color_hex(0x34C759) : lv_color_hex(0x8E8E93), 0);
    lv_obj_set_style_radius(buzzerBtn, 12, 0);
    lv_obj_add_event_cb(buzzerBtn, buzzerBtnEvent, LV_EVENT_CLICKED, NULL);
    lv_obj_t *buzzerLabel = lv_label_create(buzzerBtn);
    lv_label_set_text(buzzerLabel, buzzerEnabled ? texts->buzzerOn : texts->buzzerOff);
    setLabelFont(buzzerLabel);
    lv_obj_center(buzzerLabel);
    lv_obj_set_style_text_color(buzzerLabel, lv_color_hex(0xFFFFFF), 0);

    // Overflow card
    overflowCard = lv_obj_create(lv_screen_active());
    lv_obj_set_size(overflowCard, 280, 50);
    lv_obj_align(overflowCard, LV_ALIGN_BOTTOM_MID, 0, -5);
    lv_obj_set_style_bg_color(overflowCard, lv_color_hex(0x1C1C1E), 0);
    lv_obj_set_style_border_width(overflowCard, 0, 0);
    lv_obj_set_style_radius(overflowCard, 15, 0);
    lv_obj_set_style_shadow_width(overflowCard, 5, 0);
    lv_obj_set_style_shadow_color(overflowCard, lv_color_hex(0x000000), 0);

    // Last overflow label
    lastOverflowLabel = lv_label_create(overflowCard);
    String neverText = String(texts->lastAlert) + " " + texts->never;
    lv_label_set_text(lastOverflowLabel, neverText.c_str());
    setLabelFont(lastOverflowLabel);
    lv_obj_set_style_text_color(lastOverflowLabel, lv_color_hex(0x8E8E93), 0);
    lv_obj_align(lastOverflowLabel, LV_ALIGN_CENTER, 0, 0);
    
    // Create time setting screen (initially hidden)
    timeSettingScreen = lv_obj_create(lv_screen_active());
    lv_obj_set_size(timeSettingScreen, 320, 240);
    lv_obj_align(timeSettingScreen, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(timeSettingScreen, lv_color_hex(0x000000), 0);
    lv_obj_set_style_border_width(timeSettingScreen, 0, 0);
    lv_obj_add_flag(timeSettingScreen, LV_OBJ_FLAG_HIDDEN);

    // Time setting title
    lv_obj_t *settingTitleLabel = lv_label_create(timeSettingScreen);
    lv_label_set_text(settingTitleLabel, texts->setTime);
    setLabelFont(settingTitleLabel);
    lv_obj_set_style_text_color(settingTitleLabel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(settingTitleLabel, LV_ALIGN_TOP_MID, 0, 20);

    // Current time display
    timeDisplayLabel = lv_label_create(timeSettingScreen);
    lv_label_set_text(timeDisplayLabel, "12:00");
    setLabelFont(timeDisplayLabel);
    lv_obj_set_style_text_color(timeDisplayLabel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(timeDisplayLabel, LV_ALIGN_CENTER, 0, -30);

    // Hour controls
    hourLabel = lv_label_create(timeSettingScreen);
    lv_label_set_text(hourLabel, texts->hour);
    setLabelFont(hourLabel);
    lv_obj_set_style_text_color(hourLabel, lv_color_hex(0x8E8E93), 0);
    lv_obj_align(hourLabel, LV_ALIGN_LEFT_MID, 40, -10);

    hourUpBtn = lv_btn_create(timeSettingScreen);
    lv_obj_set_size(hourUpBtn, 40, 30);
    lv_obj_align(hourUpBtn, LV_ALIGN_LEFT_MID, 40, -40);
    lv_obj_set_style_bg_color(hourUpBtn, lv_color_hex(0x34C759), 0);
    lv_obj_set_style_radius(hourUpBtn, 8, 0);
    lv_obj_add_event_cb(hourUpBtn, hourUpEvent, LV_EVENT_CLICKED, NULL);
    lv_obj_t *hourUpLabel = lv_label_create(hourUpBtn);
    lv_label_set_text(hourUpLabel, "+");
    lv_obj_center(hourUpLabel);

    hourDownBtn = lv_btn_create(timeSettingScreen);
    lv_obj_set_size(hourDownBtn, 40, 30);
    lv_obj_align(hourDownBtn, LV_ALIGN_LEFT_MID, 40, 20);
    lv_obj_set_style_bg_color(hourDownBtn, lv_color_hex(0xFF453A), 0);
    lv_obj_set_style_radius(hourDownBtn, 8, 0);
    lv_obj_add_event_cb(hourDownBtn, hourDownEvent, LV_EVENT_CLICKED, NULL);
    lv_obj_t *hourDownLabel = lv_label_create(hourDownBtn);
    lv_label_set_text(hourDownLabel, "-");
    lv_obj_center(hourDownLabel);

    // Minute controls
    minuteLabel = lv_label_create(timeSettingScreen);
    lv_label_set_text(minuteLabel, texts->minute);
    setLabelFont(minuteLabel);
    lv_obj_set_style_text_color(minuteLabel, lv_color_hex(0x8E8E93), 0);
    lv_obj_align(minuteLabel, LV_ALIGN_RIGHT_MID, -40, -10);

    minuteUpBtn = lv_btn_create(timeSettingScreen);
    lv_obj_set_size(minuteUpBtn, 40, 30);
    lv_obj_align(minuteUpBtn, LV_ALIGN_RIGHT_MID, -40, -40);
    lv_obj_set_style_bg_color(minuteUpBtn, lv_color_hex(0x34C759), 0);
    lv_obj_set_style_radius(minuteUpBtn, 8, 0);
    lv_obj_add_event_cb(minuteUpBtn, minuteUpEvent, LV_EVENT_CLICKED, NULL);
    lv_obj_t *minuteUpLabel = lv_label_create(minuteUpBtn);
    lv_label_set_text(minuteUpLabel, "+");
    lv_obj_center(minuteUpLabel);

    minuteDownBtn = lv_btn_create(timeSettingScreen);
    lv_obj_set_size(minuteDownBtn, 40, 30);
    lv_obj_align(minuteDownBtn, LV_ALIGN_RIGHT_MID, -40, 20);
    lv_obj_set_style_bg_color(minuteDownBtn, lv_color_hex(0xFF453A), 0);
    lv_obj_set_style_radius(minuteDownBtn, 8, 0);
    lv_obj_add_event_cb(minuteDownBtn, minuteDownEvent, LV_EVENT_CLICKED, NULL);
    lv_obj_t *minuteDownLabel = lv_label_create(minuteDownBtn);
    lv_label_set_text(minuteDownLabel, "-");
    lv_obj_center(minuteDownLabel);

    // Back button
    backBtn = lv_btn_create(timeSettingScreen);
    lv_obj_set_size(backBtn, 80, 40);
    lv_obj_align(backBtn, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_set_style_bg_color(backBtn, lv_color_hex(0x007AFF), 0);
    lv_obj_set_style_radius(backBtn, 20, 0);
    lv_obj_add_event_cb(backBtn, backBtnEvent, LV_EVENT_CLICKED, NULL);
    lv_obj_t *backLabel = lv_label_create(backBtn);
    lv_label_set_text(backLabel, texts->save);
    setLabelFont(backLabel);
    lv_obj_center(backLabel);
    lv_obj_set_style_text_color(backLabel, lv_color_hex(0xFFFFFF), 0);

    // Create alert popup
    createAlertPopup();

    // Create help screen (initially hidden)
    helpScreen = lv_obj_create(lv_screen_active());
    lv_obj_set_size(helpScreen, 320, 240);
    lv_obj_set_pos(helpScreen, 0, 0);
    lv_obj_set_style_bg_color(helpScreen, lv_color_hex(0x000000), 0);
    lv_obj_set_style_border_width(helpScreen, 0, 0);
    lv_obj_add_flag(helpScreen, LV_OBJ_FLAG_HIDDEN);
    
    // Help screen title
    lv_obj_t *helpTitleLabel = lv_label_create(helpScreen);
    lv_label_set_text(helpTitleLabel, texts->helpTitle);
    setLabelFont(helpTitleLabel);
    lv_obj_set_style_text_color(helpTitleLabel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(helpTitleLabel, LV_ALIGN_TOP_MID, 0, 10);
    
    // Help scroll view
    helpScrollView = lv_obj_create(helpScreen);
    lv_obj_set_size(helpScrollView, 300, 180);
    lv_obj_align(helpScrollView, LV_ALIGN_CENTER, 0, 10);
    lv_obj_set_style_bg_color(helpScrollView, lv_color_hex(0x1C1C1E), 0);
    lv_obj_set_style_border_width(helpScrollView, 0, 0);
    lv_obj_set_style_radius(helpScrollView, 15, 0);
    lv_obj_set_scrollbar_mode(helpScrollView, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_scroll_dir(helpScrollView, LV_DIR_VER);
    
    // Help content label
    helpContent = lv_label_create(helpScrollView);
    lv_label_set_text(helpContent, texts->helpContent);
    setLabelFont(helpContent);
    lv_obj_set_width(helpContent, 280);
    lv_obj_set_style_text_color(helpContent, lv_color_hex(0xFFFFFF), 0);
    lv_label_set_long_mode(helpContent, LV_LABEL_LONG_WRAP);
    lv_obj_align(helpContent, LV_ALIGN_TOP_LEFT, 10, 10);
    
    // Help back button
    helpBackBtn = lv_btn_create(helpScreen);
    lv_obj_set_size(helpBackBtn, 80, 35);
    lv_obj_align(helpBackBtn, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_set_style_bg_color(helpBackBtn, lv_color_hex(0x007AFF), 0);
    lv_obj_set_style_radius(helpBackBtn, 15, 0);
    lv_obj_add_event_cb(helpBackBtn, helpBackBtnEvent, LV_EVENT_CLICKED, NULL);
    lv_obj_t *helpBackLabel = lv_label_create(helpBackBtn);
    lv_label_set_text(helpBackLabel, "Back");
    setLabelFont(helpBackLabel);
    lv_obj_center(helpBackLabel);
    lv_obj_set_style_text_color(helpBackLabel, lv_color_hex(0xFFFFFF), 0);

    // Initial UI update
    updateUI();
    
    // Initialize battery display
    updateBatteryDisplay();
    
    // Initialize user activity timer
    lastUserActivity = millis();

    Serial.println( "Setup done" );
}

void loop()
{
    M5.update(); // Update M5CoreS3
    
    readGroveeSensor(); // Check water tank sensor
    handleBuzzerAlert(); // Handle buzzer alerts
    updateTimeDisplay(); // Update time displays
    updateBatteryDisplay(); // Update battery display
    checkPowerSaveMode(); // Check if should enter power save mode
    
    lv_timer_handler(); /* let the GUI do its work */
    
    delay(100); /* let this time pass - slightly longer for smoother updates */
}


// Update last overflow time
void updateLastOverflowTime() {
    // Update current time from M5's internal RTC
    auto dt = M5.Rtc.getDateTime();
    currentHour = dt.time.hours;
    currentMinute = dt.time.minutes;
    
    // Save overflow time to preferences
    Preferences prefs;
    prefs.begin("tank-alert", false);
    prefs.putUInt("overflow_hour", currentHour);
    prefs.putUInt("overflow_minute", currentMinute);
    prefs.end();
    
    // Update display
    updateOverflowDisplay();
}

// Update overflow time display
void updateOverflowDisplay() {
    Preferences prefs;
    prefs.begin("tank-alert", true);
    uint32_t overflowHour = prefs.getUInt("overflow_hour", 99);
    uint32_t overflowMinute = prefs.getUInt("overflow_minute", 99);
    prefs.end();
    
    const TextStrings* texts = getCurrentTexts();
    String overflowText;
    
    if (overflowHour == 99) {
        overflowText = String(texts->lastAlert) + " " + texts->never;
    } else {
        overflowText = String(texts->lastAlert) + " " + 
                      (overflowHour < 10 ? "0" : "") + String(overflowHour) + ":" +
                      (overflowMinute < 10 ? "0" : "") + String(overflowMinute);
    }
    
    lv_label_set_text(lastOverflowLabel, overflowText.c_str());
    setLabelFont(lastOverflowLabel);
}

// Get battery level percentage
int getBatteryLevel() {
    // M5CoreS3 battery voltage measurement
    float batteryVoltage = M5.Power.getBatteryVoltage();
    
    // Convert voltage to percentage (typical Li-ion battery: 3.0V-4.2V)
    // 4.2V = 100%, 3.7V = 50%, 3.0V = 0%
    int percentage = 0;
    if (batteryVoltage >= 4.2) {
        percentage = 100;
    } else if (batteryVoltage <= 3.0) {
        percentage = 0;
    } else {
        // Linear interpolation between 3.0V and 4.2V
        percentage = (int)((batteryVoltage - 3.0) / 1.2 * 100);
    }
    
    return percentage;
}

// Update battery display
void updateBatteryDisplay() {
    int batteryLevel = getBatteryLevel();
    
    // Update battery percentage text
    String batteryText = String(batteryLevel) + "%";
    lv_label_set_text(batteryLabel, batteryText.c_str());
    setLabelFont(batteryLabel);
    
    // Update battery icon color based on level
    lv_color_t iconColor;
    if (batteryLevel > 60) {
        iconColor = lv_color_hex(0x34C759); // Green
    } else if (batteryLevel > 20) {
        iconColor = lv_color_hex(0xFF9500); // Orange
    } else {
        iconColor = lv_color_hex(0xFF453A); // Red
    }
    
    lv_obj_set_style_bg_color(batteryIcon, iconColor, 0);
}

// Update user activity timestamp
void updateUserActivity() {
    lastUserActivity = millis();
    
    // If we're in power save mode, exit it
    if (powerSaveMode) {
        exitPowerSaveMode();
    }
}

// Enter power save mode
void enterPowerSaveMode() {
    if (!powerSaveMode && !alertActive && !tankFull) {
        powerSaveMode = true;
        
        // Turn off LCD backlight
        M5.Display.setBrightness(0);
        
        Serial.println("Entering power save mode");
    }
}

// Exit power save mode  
void exitPowerSaveMode() {
    if (powerSaveMode) {
        powerSaveMode = false;
        
        // Restore LCD backlight
        M5.Display.setBrightness(normalBrightness);
        
        Serial.println("Exiting power save mode");
    }
}

// Check if should enter power save mode
void checkPowerSaveMode() {
    // Don't enter power save mode if alert is active or tank is full
    if (alertActive || tankFull) {
        return;
    }
    
    // Check if enough time has passed without user activity
    unsigned long timeSinceLastActivity = millis() - lastUserActivity;
    
    if (!powerSaveMode && timeSinceLastActivity >= POWER_SAVE_TIMEOUT) {
        enterPowerSaveMode();
    }
}
