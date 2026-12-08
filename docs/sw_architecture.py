import sys, matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch
plt.rcParams["font.family"] = "Malgun Gothic"; plt.rcParams["axes.unicode_minus"] = False

fig, ax = plt.subplots(figsize=(19.5, 12)); ax.set_xlim(0, 195); ax.set_ylim(0, 120); ax.axis("off")
ax.text(97, 116.5, "L-100 BSP 소프트웨어 구조", ha="center", fontsize=22, weight="bold")
ax.text(97, 112.5, "주 MCU MIMXRT798S (CM33 ×2, FreeRTOS)  +  독립 감시 MCU STM32G474  ·  괄호 안은 source/ 폴더",
        ha="center", fontsize=11, color="#444")

C_APP = ("#fde9d9", "#c0504d")   # customer
C_OURS = ("#dbe8f8", "#1f4e99")  # BSP deliverable
C_MW = ("#e8f3e0", "#4f7d2b")    # SDK middleware
C_SDK = ("#eeeeee", "#666666")   # SDK drivers
C_HW = ("#f7f1d7", "#8a6d00")    # hardware

def box(x, y, w, h, title, sub=None, col=C_OURS, fs=11, sfs=8.6, lw=1.4, bold=True):
    ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0.35", fc=col[0], ec=col[1], lw=lw))
    if sub:
        ax.text(x + w / 2, y + h * 0.66, title, ha="center", va="center", fontsize=fs,
                weight="bold" if bold else "normal", color=col[1])
        ax.text(x + w / 2, y + h * 0.28, sub, ha="center", va="center", fontsize=sfs, color="#222")
    else:
        ax.text(x + w / 2, y + h / 2, title, ha="center", va="center", fontsize=fs,
                weight="bold" if bold else "normal", color=col[1])

def layer_label(y, h, text, col):
    ax.text(3, y + h / 2, text, ha="left", va="center", fontsize=10, weight="bold", color=col[1])

# ---------------- RT798 (left) ----------------
X0, W = 24, 112
ax.text(X0 + W / 2, 107.5, "MIMXRT798S  cm33_core0", ha="center", fontsize=14, weight="bold", color="#1f4e99")

y = 93; h = 11
layer_label(y, h, "응용", C_APP)
box(X0, y, 74, h, "고객 응용 SW (인트세인)", "DERS · 폐루프 제어 · EMR 연동 · GUI · 알람 정책 — FreeRTOS 태스크", C_APP)
box(X0 + 77, y, 35, h, "BSP 시험 앱 (apps/)", "bsp_test · app_template\nhello_world", C_OURS, fs=10)

y = 78; h = 11
layer_label(y, h, "미들웨어\n(설정: config/)", C_MW)
mw = [("FreeRTOS", "kernel · heap_4"), ("lwIP", "TCP/IP"), ("mbedTLS", "TLS · WPA3"),
      ("wifi_nxp", "IW611 WLAN · wlcmgr"), ("BT HCI", "edgefast (옵션)"), ("GUI / FS", "LVGL · littlefs (옵션)")]
mw_w = (W - 5 * 1.6) / 6
for i, (t, s) in enumerate(mw):
    box(X0 + i * (mw_w + 1.6), y, mw_w, h, t, s, C_MW, fs=10, sfs=7.8)

y = 55; h = 20
layer_label(y, h, "BSP API\n(납품 핵심)", C_OURS)
ax.add_patch(FancyBboxPatch((X0, y), W, h, boxstyle="round,pad=0.35", fc="#f3f8ff", ec=C_OURS[1], lw=2))
ax.text(X0 + W / 2, y + h - 2.2, "BSP 공개 API  (bsp/include : bsp.h, bsp_*.h)  — 보드와 무관", ha="center",
        fontsize=11.5, weight="bold", color=C_OURS[1])
mods = [("core", "init · clock · wdt\nrtc · power"), ("storage", "nor (XSPI)\npsram"),
        ("display", "lcd · backlight\ndsi (옵션)"), ("hmi", "keypad (MAX7360)\ndoor_sw · buzzer"),
        ("comm", "uart · spi_link\ni2c · usb · irda"), ("io", "gpio · pwm\nmotor_en"),
        ("wireless", "wifi (전원·복구)\nble_hci")]
m_w = (W - 4 - 6 * 1.4) / 7
for i, (t, s) in enumerate(mods):
    box(X0 + 2 + i * (m_w + 1.4), y + 1.5, m_w, 13, t, s, C_OURS, fs=10.5, sfs=7.8)

y = 42; h = 10
layer_label(y, h, "보드 계층", C_OURS)
box(X0, y, 54, h, "boards/mimxrt700evk", "EVK + EVK-MAYA-W2 (개발용)\nboard · clock_config · pin_mux · FCB · linker", C_OURS, fs=10.5, sfs=7.8)
box(X0 + 58, y, 54, h, "boards/l100", "L-100 메인보드 (회로 확정 후)\n같은 파일 구성 · 프리셋 board 값으로 선택", C_OURS, fs=10.5, sfs=7.8)

y = 29; h = 10
layer_label(y, h, "SDK 드라이버", C_SDK)
box(X0, y, W, h, "MCUXpresso SDK 26.09  fsl_* 드라이버  (mcuxsdk_26.09.00/, git 제외)",
    "XSPI · LCDIF · MIPI-DSI · LPUART · LPSPI · LPI2C · GPIO · CTIMER/SCT · RTC · WWDT · uSDHC(SDIO) · USB · MU(코어간)",
    C_SDK, fs=10.5, sfs=8.2)

y = 13; h = 13
layer_label(y, h, "하드웨어", C_HW)
hw = [("RT798", "core0 / core1"), ("Octal NOR\nPSRAM", None), ("LCD · 백라이트\nDoor B/D", None),
      ("모터 B/D\n센서 · I2C", None), ("MAYA-W266", "SDIO · BT UART")]
hw_w = (W - 4 * 1.6) / 5
for i, (t, s) in enumerate(hw):
    box(X0 + i * (hw_w + 1.6), y, hw_w, h, t, s, C_HW, fs=10, sfs=8)

box(X0, 3.5, 54, 7, "apps/bsp_test_core1  (cm33_core1)", "듀얼코어 검수 · MU/공유메모리로 core0와 통신", C_OURS, fs=9.5, sfs=7.8)
box(X0 + 58, 3.5, 54, 7, "common/  (두 MCU 공용)", "MCU간 SPI 프레임 정의 · CRC", C_OURS, fs=9.5, sfs=7.8)

# ---------------- STM32G474 (right) ----------------
GX, GW = 155, 37
ax.text(GX + GW / 2, 107.5, "STM32G474  (독립 감시)", ha="center", fontsize=14, weight="bold", color="#1b7a4a")
box(GX, 93, GW, 11, "감시 응용 (인트세인)", "하트비트 · 모터 감시\n폐색·기포 판단 · 종료", C_APP, fs=10.5, sfs=8)
box(GX, 78, GW, 11, "(미들웨어 없음)", "베어메탈 또는 경량 RTOS", C_SDK, fs=10, sfs=8, bold=False)
box(GX, 55, GW, 20, "감시 BSP", "(supervisor_g474/bsp)\n\nadc · dac · spi_link\nuart_rx(2ch) · fram\ngpio · wdt · shutdown", C_OURS, fs=11, sfs=8.4)
box(GX, 42, GW, 10, "검수 시험", "supervisor_g474/tests\n검수표 28~38", C_OURS, fs=10, sfs=8)
box(GX, 29, GW, 10, "STM32CubeG4 HAL", "Drivers/ (git 제외 예정)", C_SDK, fs=10, sfs=8)
box(GX, 13, GW, 13, "STM32G474 · FRAM", "센서 ADC · 스피커 DAC\n모터 허용 · 전원 유지", C_HW, fs=10, sfs=8)

yl = 63
ax.annotate("", xy=(GX - 0.6, yl), xytext=(X0 + W + 0.6, yl),
            arrowprops=dict(arrowstyle="<|-|>", color="#1b7a4a", lw=2.4))
ax.text((X0 + W + GX) / 2, yl + 2, "SPI 링크", ha="center", fontsize=10, weight="bold", color="#1b7a4a")
ax.text((X0 + W + GX) / 2, yl - 4, "하트비트 · 상태\n(common/ 프레임)", ha="center", fontsize=8, color="#1b7a4a")

lg = [(C_APP, "고객 범위 (응용)"), (C_OURS, "BSP 납품 범위"), (C_MW, "SDK 미들웨어 (재사용)"),
      (C_SDK, "SDK / HAL 드라이버"), (C_HW, "하드웨어")]
for i, (c, t) in enumerate(lg):
    lx = GX - 1 + (i % 2) * 21
    ly = 9 - (i // 2) * 3.3
    ax.add_patch(FancyBboxPatch((lx, ly - 1), 2.6, 2, boxstyle="round,pad=0.15", fc=c[0], ec=c[1], lw=1.2))
    ax.text(lx + 3.6, ly, t, va="center", fontsize=8.5)

fig.savefig(sys.argv[1], dpi=160, bbox_inches="tight", facecolor="white")
