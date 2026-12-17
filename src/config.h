#ifndef CONFIG_H
#define CONFIG_H

// ==================== OLED Display Configuration ====================
#define SCREEN_WIDTH    128
#define SCREEN_HEIGHT   64
#define OLED_SDA        8
#define OLED_SCL        9
#define OLED_RESET      -1
#define SCREEN_ADDRESS  0x3C
#define I2C_CLOCK_HZ    400000   // I²C 时钟（100k→400k，帧传输约 92ms→23ms）

// ==================== MPU6050 Sensor Configuration ====================
#define MPU6050_SDA     8    // Shared SDA pin with OLED
#define MPU6050_SCL     9    // Shared SCL pin with OLED
#define MPU6050_ADDR    0x68 // Default I2C address for MPU6050

// ==================== ACTIVE TOF Module Configuration ====================
// 当前使用 600m 版本（9600 波特率）。50m 版本配置保留备查，TOF_ACTIVE=600 时不参与编译。
#define TOF_ACTIVE 600 // 600 = 600m 版（启用）；50 = 50m 版（停用）
#if TOF_ACTIVE == 50
// ---------- 50m 版本：停用（如需启用，把上面 TOF_ACTIVE 改为 50）----------
#define UART_RX         20   // ESP32C3 GPIO20 (RX)
#define UART_TX         21   // ESP32C3 GPIO21 (TX)
#define UART_BAUDRATE   115200 // Baud rate
#define TOF_MIN_DISTANCE 0.1f  // Minimum valid distance 0.1 meters
#define TOF_MAX_DISTANCE 50.0f // Maximum valid distance 50 meters
#define TOF_RAW_DIVISOR  10000.0f // Raw data divisor (e.g., 570.00 / 10000 = 0.057m)
#elif TOF_ACTIVE == 600
// ---------- 600m 版本：启用（9600 波特率）----------
#define UART_RX         5   // ESP32C3 GPIO5 (RX)
#define UART_TX         6   // ESP32C3 GPIO6 (TX)
// #define TOF_POWER_ON    7   // ESP32C3 GPIO7 (Power On)
#define UART_BAUDRATE   9600 // Baud rate（600m 模块默认 9600）
#define TOF_MIN_DISTANCE 0.1f  // Minimum valid distance 0.1 meters 
#define TOF_MAX_DISTANCE 600.0f // Maximum valid distance 600 meters

#endif
// ==================== 5-Way Button Pin Configuration ====================
#define BTN_UP          0
#define BTN_DOWN        1  
#define BTN_LEFT        2
#define BTN_RIGHT       3
#define BTN_ENTER       4

// ==================== Menu System Configuration ====================
#define MAX_MENU_ITEMS      10
#define MAX_SUBMENU_DEPTH   3
#define ITEMS_PER_PAGE      3

// ==================== Button Debounce Configuration ====================
#define DEBOUNCE_DELAY      50  // Debounce delay 50ms

// ==================== Long-press Repeat Configuration ====================
#define BTN_REPEAT_DELAY    320  // 首次重复前按住时长 (ms)
#define BTN_REPEAT_FIRST    110  // 首次重复间隔 (ms)
#define BTN_REPEAT_MIN      45   // 加速到的最小间隔 (ms)
#define BTN_REPEAT_STEP     18   // 每次重复缩短的间隔 (ms)

// ==================== Ballistic Calibration Configuration ====================
#define MOUNT_ANGLE_OFFSET  0  // Sight mounting angle offset (in pixels), default is 0

// ==================== Main Display Configuration ====================
#define SIGHT_HEIGHT_MM           50     // Sight height above bore (millimeters)
#define DROP_POINT_PX_PER_MOA     0.25f  // Pixel/MOA conversion factor
#define DROP_POINT_PX_PER_RADIAN  12.0f  // Radian to pixel conversion factor (reduced from 100.0f to 12.0f to fit 64-pixel high screen)
#define DROP_POINT_BLINK_INTERVAL 500    // Drop point blink interval (ms)

// ==================== Dynamic Crosshair ====================
// 动态准星：中心白点 + 四段十字线，十字线距白点的缝隙随抖动强度实时开合
#define DYNAMIC_CROSS_ARM_LEN  4   // 每段臂长（px）
#define DYNAMIC_CROSS_ARM_TH   1   // 臂宽（px，1~2）
#define DYNAMIC_CROSS_GAP_MIN  3   // 静止时的缝隙（px）
#define DYNAMIC_CROSS_GAP_MAX  12  // 最大抖动时的缝隙（px）

// ==================== Filtering Coefficient Configuration ====================
#define DISTANCE_LPF_ALPHA        0.2f   // Distance filtering coefficient (reduced to 0.2 to match new smoothing strategy)
// #define COORD_LPF_ALPHA           0.2f   // Coordinate filtering coefficient (removed, using moving average filter instead)
#define IMU_LPF_ALPHA             0.1f   // IMU angle filtering coefficient (retained but no longer used)

// ==================== IMU Stability Calculation Configuration ====================
#define STABILITY_WINDOW_SIZE     8      // Stability calculation sliding window size
#define STABILITY_UPDATE_INTERVAL 200    // Stability update interval (ms)

// ==================== Shot Detection Configuration ====================
#define SHOT_DETECTION_WINDOW          3000   // Shot detection window time (ms) - changed from 500ms to 3000ms
#define SHOT_SAMPLING_WINDOW           50     // Short sampling window for vibration feature extraction (ms)
#define SHOT_DETECTION_THRESHOLD       4.0f   // Vibration threshold (m/s²)
#define SHOT_DETECTION_COOLDOWN        2000   // Cooldown time after shot detection (ms)
#define CONSECUTIVE_DETECTIONS_REQUIRED 3      // Number of consecutive detections required to confirm a shot

// ==================== Update Interval Configuration ====================
#define MAIN_DISPLAY_UPDATE_INTERVAL   10    // Main display update interval (ms)
#define MEASUREMENT_INTERVAL          100   // Measurement interval (ms)

// ==================== Tilt Ballistic Correction Configuration ====================
#define TILT_CORRECTION_SCALE         1.0f  // Tilt correction magnitude scale factor, default 100% (1.0f = 100%)

// ==================== Bullet Velocity Configuration ====================
#define BULLET_VELOCITY_DEFAULT       50    // Default bullet velocity (m/s)
#define BULLET_VELOCITY_MIN           1     // Minimum bullet velocity (m/s)
#define BULLET_VELOCITY_MAX           500   // Maximum bullet velocity (m/s)

// ==================== MPU6050 Calibration Configuration ====================
#define MPU6050_CALIBRATION_SAMPLES   200   // Collect 200 samples
#define MPU6050_CALIBRATION_DELAY   10      // 10ms interval between each sample

// ==================== Default Wind Speed and Direction Configuration ====================
#define DEFAULT_WIND_SPEED   0.0f  // Default wind speed (m/s)
#define DEFAULT_WIND_DIRECTION 0.0f // Default wind direction (radians)

// ==================== Ammunition Type Configuration ====================
// 弹种：0 = 水弹（原版三点校准模型），1 = 软弹（空气动力学模型）
#define AMMO_TYPE_WATER       0
#define AMMO_TYPE_FOAM        1
#define AMMO_TYPE_DEFAULT     AMMO_TYPE_WATER

// ==================== Foam Dart Aerodynamic Configuration ====================
// 短海绵弹：直径 13 mm，长度约 36 mm，质量 0.8~1.5 g
#define FOAM_DART_DIAMETER_M     0.013f   // Dart diameter (m)
#define FOAM_DART_LENGTH_M       0.036f   // Dart length (m)
#define FOAM_DART_MASS_MIN_G     0.8f     // Minimum dart mass (g)
#define FOAM_DART_MASS_MAX_G     1.5f     // Maximum dart mass (g)
#define FOAM_DART_MASS_STEP_G    0.1f     // Mass adjustment step (g)
#define FOAM_DART_MASS_DEFAULT_G 1.0f     // Default dart mass (g)
#define FOAM_DRAG_COEFF          0.60f    // Drag coefficient Cd (blunt foam nose 0.5~0.7)
#define AIR_DENSITY_KGM3         1.225f   // Air density at sea level, 15 degC (kg/m^3)
#define FOAM_WIND_FOLLOW         0.85f    // Wind-follow factor for slow, light projectiles
#define FOAM_MIN_IMPACT_SPEED    2.0f     // Below this impact speed the solution is invalid (m/s)
#define FOAM_MAX_RANGE_M         60.0f    // Hard limit for foam-dart solutions (m)
// 软弹模式下角度到像素的名义比例：水弹靠三点校准实测像素，软弹无校准数据，
// 4 倍放大便于在 64 像素高的屏幕上看到下坠（约 1 度 = 0.84 像素），
// 需要精确零点时用「安装角度」页微调。
#define FOAM_DROP_PX_PER_RADIAN  48.0f

#endif // CONFIG_H