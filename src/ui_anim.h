#ifndef UI_ANIM_H
#define UI_ANIM_H

#include <Adafruit_SSD1306.h>
#include <Arduino.h>

// 菜单/设置页的交互手感层（不涉及弹道、校准、EEPROM 逻辑）
//  - Press/Release：按下只做视觉反馈，松手才触发动作
//  - 弹簧动画：按下收缩量、页面转场进度都由阻尼弹簧驱动
//  - 页栈转场：进入子页从右滑入，返回菜单从左滑入（整帧位移）

void uiAnimInit();
void uiAnimTick();                 // 主循环每轮调用一次（约 10ms）

bool uiConfirmClicked();           // 确认键（ENTER 或 RIGHT）松开的一次性事件
bool uiConfirmHeld();              // 确认键是否按住（用于按下反馈）

int uiPressInset();                // 高亮条左右内缩像素（0~2）
void uiHighlight(Adafruit_SSD1306* d, int x, int y, int w, int h);  // 固定高亮条（无连接动画，保留给特殊页）

// —— 流体选框 ——
// 列表页只需在“选中行”上报一次目标行，其余全部由 uiDisplay() 完成：
//   - 选框用「异或」绘制，所以行文字一律画白色即可，被覆盖处自动变黑（反白）
//   - 选框在旧行与新行之间被弹簧拉扯，先向运动方向探出 3px（趋势）再吸附回来
void uiSelectTarget(int rowY);
void uiSelectReset(int rowY);        // 瞬时把选框定位到目标行（无弹簧动画，用于「校准完成」等状态切换）
void uiSelectSuppress(bool on);      // 抑制选框绘制（用于无列表的调整子屏，如校准/归零/安装角度调整态）
void uiSelectWidth(int px);          // 上报当前选中行文字宽度，反白条自适应贴合（宽度用弹簧柔和伸缩）

// 列表越界回弹：在边界仍按键时调用 dir=+1（底部）/ -1（顶部），松开传 0
void uiListBoundary(int dir);
int  uiListOffset();          // 行的附加 Y 位移（负值=内容上移）
bool uiAnimBusy();            // 是否还有动画在跑（需要继续重绘）
int  uiAdjustStep();          // 数值步进：短按 1、长按 2、更久 3
// 右侧滚动进度条（上下箭头之间的竖条）
void uiScrollbar(Adafruit_SSD1306* d, int x, int y0, int h, int offset, int visible, int total);
void uiHeader(Adafruit_SSD1306* d);                // 页头：黑底白字（只设文字色）
int uiPressOffsetY();              // 内容下沉像素（0 或 1）

void uiModeChanged(bool toMenu);   // 模式切换时调用：true=回菜单，false=进子页
bool uiTransitionActive();
void uiAnimCancel();               // 取消进行中的滑入/回弹（渐隐转场接管屏幕时调用）
void uiDisplay(Adafruit_SSD1306* d);   // 转场位移后输出到屏

#endif  // UI_ANIM_H
