#include <BleKeyboard.h>
#include <USB.h>
#include <USBHIDKeyboard.h>

// ==== ピン定義 ====
// 実機の配線に合わせて書き換えてください
#define PIN_PUSHED       D2   // key 信号 (TP1684)
#define PIN_PUSHED_HYS   D3   // hys 信号
#define PIN_ROWA         D4   // rowA (HC4051 S0)
#define PIN_ROWB         D5   // rowB (HC4051 S1)
#define PIN_ROWC         D6   // rowC (HC4051 S2)
#define PIN_COLA         D7   // colA (LS145 A)
#define PIN_COLB         D8   // colB (LS145 B)
#define PIN_COLC         D9   // colC (LS145 C)
#define PIN_COLD         D10  // colD (LS145 D, ストローブ)

// ==== キーボードデバイス ==== 
BleKeyboard BleKeyboard("HHKBpro2", "Yuki", 100);
USBHIDKeyboard USBKeyboard;

// ==== 状態管理 ====
int currentLayer = 0;

// 3bit → 0〜7
inline int encode3(int a, int b, int c) {
  return (a ? 1 : 0) | (b ? 2 : 0) | (c ? 4 : 0);
}

// 行選択
void selectRow(int r) {
  digitalWrite(PIN_ROWA, (r & 0x01) ? HIGH : LOW);
  digitalWrite(PIN_ROWB, (r & 0x02) ? HIGH : LOW);
  digitalWrite(PIN_ROWC, (r & 0x04) ? HIGH : LOW);
}

// 列選択
void selectCol(int c) {
  digitalWrite(PIN_COLA, (c & 0x01) ? HIGH : LOW);
  digitalWrite(PIN_COLB, (c & 0x02) ? HIGH : LOW);
  digitalWrite(PIN_COLC, (c & 0x04) ? HIGH : LOW);
}

uint8_t layer[2][8][8] = {
  // =========================
  // layer 0（通常レイヤー）
  // =========================
  {
    { 0x1F, 0x14, 0x1A, 0x16, 0x04, 0x1D, 0x1B, 0x06 }, // 2 q w s a z x c
    { 0x20, 0x21, 0x15, 0x08, 0x07, 0x09, 0x19, 0x05 }, // 3 4 r e d f v b
    { 0x22, 0x23, 0x1C, 0x17, 0x0A, 0x0B, 0x11, 0x00 }, // 5 6 y t g h n -
    { 0x1E, 0x29, 0x2B, 0xE0, 0xE1, 0xE2, 0xE3, 0x2C }, // 1 Esc Tab LCtrl LShift LAlt LGUI Space
    { 0x24, 0x25, 0x18, 0x0C, 0x0E, 0x0D, 0x10, 0x00 }, // 7 8 u i k j m -
    { 0x31, 0x35, 0x4C, 0x28, 0x00, 0xE5, 0xE6, 0xE7 }, // \ ` Delete Enter - RShift RAlt RGUI
    { 0x26, 0x27, 0x12, 0x13, 0x33, 0x0F, 0x36, 0x00 }, // 9 0 o p ; l , -
    { 0x2D, 0x2E, 0x30, 0x2F, 0x34, 0x38, 0x37, 0x00 }  // - = ] [ ' / . -
  },

  // =========================
  // layer 1（Fn レイヤー）
  // =========================
  {
    { 0x3B, 0x3A, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00 }, // F2 F1 F3
    { 0x3D, 0x3E, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00 }, // F4 F5 F6
    { 0x40, 0x41, 0x42, 0x00, 0x00, 0x00, 0x00, 0x00 }, // F7 F8 F9
    { 0x43, 0x44, 0x45, 0x00, 0x00, 0x00, 0x00, 0x00 }, // F10 F11 F12
    { 0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
    { 0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
    { 0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
    { 0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00 }
  }
};
void setup() {
  pinMode(PIN_PUSHED, INPUT);        // TP1684(key)
  pinMode(PIN_PUSHED_HYS, INPUT);    // hys

  pinMode(PIN_ROWA, OUTPUT);
  pinMode(PIN_ROWB, OUTPUT);
  pinMode(PIN_ROWC, OUTPUT);

  pinMode(PIN_COLA, OUTPUT);
  pinMode(PIN_COLB, OUTPUT);
  pinMode(PIN_COLC, OUTPUT);

  pinMode(PIN_COLD, OUTPUT);
  digitalWrite(PIN_COLD, HIGH);      // アイドル時は High

  BleKeyboard.begin();
  USBKeyboard.begin();
}

// 1キー分を HHKB 仕様に合わせて読む
void scanKey(int row, int col) {
  selectRow(row);
  selectCol(col);

  // 5us 待ってアナログ回路安定を模倣
  delayMicroseconds(5);

  // colD を Low にしてストローブ（10us）
  digitalWrite(PIN_COLD, LOW);
  delayMicroseconds(10);

  // このタイミングで key/hys が有効
  bool key_now  = (digitalRead(PIN_PUSHED) == LOW);      // 押下で Low
  bool key_prev = (digitalRead(PIN_PUSHED_HYS) == LOW);  // hys は「前回の状態」

  digitalWrite(PIN_COLD, HIGH);

  uint8_t keycode = layer[currentLayer][row][col];
  if (keycode == 0) return;

  // 押下エッジ: 今押されていて、前回は押されていない
  if (key_now && !key_prev) {
    USBKeyboard.press(keycode);
    BleKeyboard.press(keycode);
  }

  // 離しエッジ: 今離されていて、前回は押されていた
  if (!key_now && key_prev) {
    USBKeyboard.release(keycode);
    BleKeyboard.release(keycode);
  }
}

void loop() {
  // Fn（ROW=5, COL=4）の状態を先に見てレイヤー決定
  selectRow(5);
  selectCol(4);
  delayMicroseconds(5);
  digitalWrite(PIN_COLD, LOW);
  delayMicroseconds(10);
  bool fn_now = (digitalRead(PIN_PUSHED) == LOW);
  digitalWrite(PIN_COLD, HIGH);
  currentLayer = fn_now ? 1 : 0;

  // 全キー走査（8×8）
  for (int r = 0; r < 8; r++) {
    for (int c = 0; c < 8; c++) {
      // Fn キー自身も通常キーとして扱いたければここで scanKey する
      scanKey(r, c);
    }
  }

  // スキャン周期を HHKB に近づけるならここで調整（例：15ms）
  // delayMicroseconds(15000);
}