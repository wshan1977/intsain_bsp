import sys, matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle
plt.rcParams["font.family"] = "Malgun Gothic"; plt.rcParams["axes.unicode_minus"] = False

fig, ax = plt.subplots(figsize=(13, 12.1)); ax.set_xlim(0, 162); ax.set_ylim(0, 151); ax.axis("off")

BAND_APP = "#a9cdf0"   # application / OS
BAND_BSP = "#66669a"   # BSP
BAND_SDK = "#9a9aa6"   # vendor SDK / HAL
BAND_HW = "#993300"    # hardware
PANEL = "#c4c4c4"
EDGE = "#333333"


def rect(x0, y0, x1, y1, fc, ec=EDGE, lw=0.9):
    ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, fc=fc, ec=ec, lw=lw))


def wbox(x0, y0, x1, y1, text, fs=7.6, bold=False):
    rect(x0, y0, x1, y1, "white")
    ax.text((x0 + x1) / 2, (y0 + y1) / 2, text, ha="center", va="center", fontsize=fs,
            weight="bold" if bold else "normal", linespacing=1.25)


def label(x, y, text, col="black", fs=10):
    ax.text(x, y, text, ha="left", va="center", fontsize=fs, weight="bold", color=col)


def darrow(x, y0, y1, col="black", lw=1.3):
    ax.annotate("", xy=(x, y1), xytext=(x, y0),
                arrowprops=dict(arrowstyle="<|-|>,head_length=0.5,head_width=0.22", color=col, lw=lw,
                                shrinkA=0, shrinkB=0))


def row(x0, x1, y0, y1, items, gap=1.2, fs=7.2):
    w = (x1 - x0 - gap * (len(items) - 1)) / len(items)
    for i, t in enumerate(items):
        wbox(x0 + i * (w + gap), y0, x0 + i * (w + gap) + w, y1, t, fs=fs)


ax.text(81, 148, "L-100 소프트웨어 구조", ha="center", fontsize=15, weight="bold")

# ================= MIMXRT798S =================
L0, L1 = 4, 104
ax.text((L0 + L1) / 2, 142.5, "MIMXRT798S  cm33_core0", ha="center", fontsize=11, weight="bold")

# application / OS
rect(L0, 106, L1, 139, BAND_APP, ec="#5f7f9f")
rect(7, 121, 101, 137.5, "white")
wbox(9, 126.5, 40, 135.5, "BSP 시험 앱\n(apps/bsp_test_app)", fs=8)
wbox(43, 126.5, 99, 135.5, "고객 응용 SW\nDERS · 폐루프 제어 · EMR 연동 · GUI · 알람", fs=8)
ax.text(9, 123.3, "응용", fontsize=9, weight="bold", va="center")
wbox(7, 110, 62, 118, "FreeRTOS\nkernel · heap_4 · 태스크 · 큐 · 세마포어 · 타이머", fs=7.8)
wbox(76, 110, 101, 118, "LVGL (옵션)", fs=7.8)
label(L0 + 1.5, 107.8, "응용 · OS", fs=9.5)

# BSP
rect(L0, 50, L1, 104, BAND_BSP, ec="#3f3f6f")
rect(7, 69, 101, 101.5, PANEL, ec="#888888")
wbox(10, 93, 98, 99.5, "BSP 공개 API   (bsp/include : bsp.h, bsp_*.h)", fs=8)
row(10, 98, 76, 90.5, ["core\n\ninit · clock\nwdt · rtc\npower", "storage\n\nnor\npsram\nfs",
                       "display\n\nlcd\nbacklight\ndsi", "hmi\n\nkeypad\ndoor_sw\nbuzzer",
                       "comm\n\nuart · i2c\nspi_link\nusb · irda", "io\n\ngpio\npwm\nmotor_en",
                       "wireless\n\nwifi\n(전원·복구)\nble_hci", "network\n\nnet\n(소켓)\ntls"])
ax.text(10, 72, "BSP 구현 (bsp/)", fontsize=9, weight="bold", va="center")
wbox(7, 55, 74, 64.5, "보드 계층  boards/l100\n핀 · 클럭 · MPU · FCB · 링커 · 보드 함수 · SDK 보드 콜백", fs=7.8)
label(L0 + 1.5, 51.8, "L-100 BSP", col="white", fs=9.5)

# vendor SDK
rect(L0, 16, L1, 46, BAND_SDK, ec="#666670")
row(30, 101, 34, 43, ["wifi_nxp", "sdmmc", "USB\n스택", "lwIP", "mbedTLS", "littlefs", "BT HCI\n(옵션)"], gap=1.0)
wbox(7, 21, 101, 30, "fsl_* 드라이버\nXSPI · LCDIF · MIPI-DSI · LPUART · LPSPI · LPI2C · GPIO · CTIMER · IRTC · WWDT · uSDHC · USB · MU",
     fs=7.6)
label(L0 + 1.5, 17.8, "NXP MCUXpresso SDK 26.09", col="white", fs=9.5)

# hardware
rect(L0, 2, L1, 13, BAND_HW, ec="#662200")
ax.text((L0 + L1) / 2, 9, "하드웨어", ha="center", va="center", fontsize=12, weight="bold", color="white")
ax.text((L0 + L1) / 2, 5, "RT798 · Octal NOR · PSRAM · LCD · Door B/D · 모터 B/D · 센서 · MAYA-W266",
        ha="center", va="center", fontsize=7.8, color="white")

# arrows
darrow(34, 118, 121)                    # app <-> FreeRTOS
darrow(88, 118, 121)                    # app <-> LVGL
darrow(69, 99.5, 121)                   # app <-> BSP API
darrow(88, 99.5, 110)                   # LVGL <-> BSP (lcd)
darrow(20, 64.5, 69, col="white")       # BSP <-> board
darrow(55, 64.5, 69, col="white")
darrow(88, 43, 69)         # BSP <-> SDK middleware
darrow(18, 30, 55)         # board/BSP <-> fsl drivers
darrow(65, 30, 34)                      # middleware <-> drivers
darrow(54, 13, 21, col="#f39c12", lw=1.6)

# ================= STM32G474 =================
R0, R1 = 114, 158
ax.text((R0 + R1) / 2, 142.5, "STM32G474  (독립 감시)", ha="center", fontsize=11, weight="bold")

rect(R0, 106, R1, 139, BAND_APP, ec="#5f7f9f")
rect(117, 121, 155, 137.5, "white")
wbox(119, 126.5, 136, 135.5, "감시 응용\n하트비트 · 모터 감시\n폐색 · 기포 · 종료", fs=7.2)
wbox(138, 126.5, 153, 135.5, "BSP 시험\n(tests)", fs=7.4)
ax.text(119, 123.3, "응용", fontsize=9, weight="bold", va="center")
wbox(117, 110, 155, 118, "OS 없음 (베어메탈)\n메인 루프 + 타이머 인터럽트", fs=7.6)
label(R0 + 1.5, 107.8, "응용 · OS", fs=9.5)

rect(R0, 50, R1, 104, BAND_BSP, ec="#3f3f6f")
rect(117, 69, 155, 101.5, PANEL, ec="#888888")
wbox(119.5, 93, 152.5, 99.5, "감시 BSP API", fs=8)
mods = ["adc", "dac", "spi_link", "uart_rx", "fram", "gpio", "wdt", "shutdown"]
for i, m in enumerate(mods):
    c, r = i % 2, i // 2
    x0 = 119.5 + c * 17
    y1 = 90.5 - r * 4
    wbox(x0, y1 - 3.2, x0 + 16, y1, m, fs=7.2)
ax.text(119.5, 72, "BSP 구현", fontsize=9, weight="bold", va="center")
wbox(117, 55, 155, 64.5, "보드 설정\n핀 · 클럭", fs=7.8)
label(R0 + 1.5, 51.8, "감시 BSP", col="white", fs=9.5)

rect(R0, 16, R1, 46, BAND_SDK, ec="#666670")
wbox(117, 25, 155, 39, "STM32CubeG4 HAL\nDrivers/", fs=8)
label(R0 + 1.5, 17.8, "ST HAL", col="white", fs=9.5)

rect(R0, 2, R1, 13, BAND_HW, ec="#662200")
ax.text((R0 + R1) / 2, 9, "하드웨어", ha="center", va="center", fontsize=12, weight="bold", color="white")
ax.text((R0 + R1) / 2, 5, "STM32G474 · FRAM", ha="center", va="center", fontsize=7.8, color="white")

darrow(136, 118, 121)
darrow(136, 99.5, 110)
darrow(136, 64.5, 69, col="white")
darrow(136, 39, 55)
darrow(136, 13, 25, col="#f39c12", lw=1.6)

# inter-MCU link
ax.annotate("", xy=(R0 + 3, 85), xytext=(L1 - 3, 85),
            arrowprops=dict(arrowstyle="<|-|>,head_length=0.5,head_width=0.25", color="#d62728", lw=1.8,
                            shrinkA=0, shrinkB=0))
ax.text((L1 + R0) / 2, 87.5, "SPI", ha="center", fontsize=8.5, weight="bold")

fig.savefig(sys.argv[1], dpi=160, bbox_inches="tight", facecolor="white")
