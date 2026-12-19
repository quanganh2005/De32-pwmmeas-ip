# Đề 32: Thiết kế IP `pwmmeas_ip` đo độ rộng xung mức cao/thấp và chu kỳ (Input Capture)

Báo cáo và mã nguồn đồ án môn **Thiết kế hệ thống nhúng** — Học viện Kỹ thuật Mật mã (Khoa Điện tử - Vi mạch).

- **Sinh viên thực hiện:** Phạm Quang Anh — MSSV: `DT070202` — Lớp: `L02`
- **Giảng viên hướng dẫn:** ThS. Nguyễn Thanh Ngọc
- **Kit phần cứng:** Digilent Arty A7-35T (`xc7a35ticsg324-1L`), Clock hệ thống `100 MHz` (`1 tick = 10 ns`)
- **Công cụ:** Xilinx Vivado 2022.2 & Vitis 2022.2
- **Ngôn ngữ:** VHDL (RTL IP), SystemVerilog (Testbench), C (MicroBlaze Bare-metal)

---

## 1. Cấu trúc thư mục

    .
    ├── README.md                  # Tài liệu mô tả đồ án
    ├── pwmmeas_ip_1_0/            # Custom IP AXI4-Lite Slave đã đóng gói (VHDL, component.xml)
    ├── pwmmeas_ip_tb.sv           # Testbench mô phỏng với AXI Verification IP
    ├── arty_a7_35t.xdc            # File ràng buộc gán chân vật lý trên kit Arty A7-35T
    ├── de32_pwmeas.xsa            # File xuất phần cứng từ Vivado dùng cho Vitis
    ├── helloworld.c               # Ứng dụng C chạy trên MicroBlaze (ISR, BTN/LED, UART)
    └── images/                    # Ảnh minh chứng mô phỏng, thực nghiệm và tài nguyên

---

## 2. Bản đồ 8 thanh ghi AXI4-Lite (`Base Address: 0x44A00000`)

| Offset | Tên thanh ghi | Quyền | Mô tả |
| :---: | :--- | :---: | :--- |
| `0x00` | `CTRL` | R/W | `bit 0`: `EN`, `bit 1`: `SOFT_RST`, `bit 2`: `IRQ_EN` |
| `0x04` | `STATUS` | R | `bit 0`: `VALID`, `bit 1`: `IRQ`, `bit 2`: `OVF`, `bit 3`: `PWM_LVL` |
| `0x08` | `HIGH_CNT` | R | Số tick ở mức cao ($T_{on}$) |
| `0x0C` | `LOW_CNT` | R | Số tick ở mức thấp ($T_{off}$) |
| `0x10` | `PERIOD_CNT` | R | Tổng số tick của một chu kỳ ($T = T_{on} + T_{off}$) |
| `0x14` | `MEAS_CNT` | R | Tổng số chu kỳ xung hợp lệ đã đo |
| `0x18` | `IP_ID` | R | Mã nhận dạng cố định `0x50573332` (`"PW32"`) |
| `0x1C` | `IRQ_CLR` | W | Ghi `1` để xóa cờ ngắt phần cứng `irq` |

---

## 3. Sơ đồ đấu nối chân & Điều khiển trên kit Arty A7-35T

### Sơ đồ chân loopback (`JA1 <-> JA2`)

Hệ thống dùng `axi_timer_0` tự phát xung PWM mẫu nối vòng qua dây jumper ngoài vào `pwmmeas_ip_0`, xử lý ngắt cứng qua `axi_intc` và giao tiếp UART (`COM7`, baud `9600`).

| Nguồn phát (`axi_timer_0`) | Chân kit Arty A7-35T | Đầu vào đo (`pwmmeas_ip_0`) |
| :---: | :---: | :---: |
| `pwm0` (`G13`) | `JA1` ↔ dây jumper ↔ `JA2` | `pwm_in` (`B11`) |

### Điều khiển nút bấm, LED & UART

- **4 Nút bấm (`BTN0 – BTN3`):**
  - `BTN0`: Phát `1000 Hz – Duty 25%` (chuyển sang `MANUAL`)
  - `BTN1`: Phát `1000 Hz – Duty 50%` (chuyển sang `MANUAL`)
  - `BTN2`: Phát `2000 Hz – Duty 75%` (chuyển sang `MANUAL`)
  - `BTN3`: Bật / Tắt chế độ **AUTO** (tự xoay vòng 3 mức mỗi 3 giây)
- **4 LED đơn (`LED0 – LED3`):** Sáng `1 / 2 / 3 / 4` đèn theo mức Duty đo thực tế; tắt hết khi rút dây jumper mất xung.
- **Lệnh Vitis Serial Terminal:**
  - `d`: Dump toàn bộ 8 thanh ghi (`0x00` đến `0x1C`) và giải mã thanh ghi `STATUS`
  - `r`: Soft Reset bộ đếm phần cứng và đưa số ngắt `IRQ` về `0`
  - `f`: Chuyển đổi tần số phát (`500 Hz → 1000 Hz → 2000 Hz → 5000 Hz`)

---

## 4. Kết quả mô phỏng & thực nghiệm

### Sơ đồ Block Design
![Block Design](images/block_design.png)

### Mô phỏng XSim (`pwmmeas_ip_tb.sv`)
![Waveform](images/waveform.png)

### Kết quả đo trên Vitis Serial Terminal
![Terminal Auto 25 50](images/term_auto_25_50.png)
![Terminal Auto 75 25 50](images/term_auto_75_25_50.png)

### Kiểm tra Dump 8 thanh ghi (lệnh `d`)
![Register Dump](images/term_reg_dump.png)

### Báo cáo tài nguyên & Định thời (Vivado Implementation)
![Utilization](images/vivado_utilization.png)
![Timing Summary](images/vivado_timing.png)

---

## 5. Báo cáo & Video Demo

- **Báo cáo PDF:** [Bao_Cao_TKHTN_De32_Pham_Quang_Anh.pdf](report/Bao_Cao_TKHTN_De32_Pham_Quang_Anh.pdf)
- **Video Demo kit chạy thực tế:** [Xem video trên Google Drive](https://drive.google.com/file/d/17a7diHoVGxA8MUtklwQn32eGyYJ98Lrv/view?usp=sharing)