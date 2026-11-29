<div align="center">

**BỘ GIAO THÔNG VẬN TẢI**  
**TRƯỜNG ĐH GIAO THÔNG VẬN TẢI TP. HCM**  
`-----❖-----`

# BÁO CÁO MÔN HỌC
## INTERNET VẠN VẬT (IOT)

### **ĐỀ TÀI:** HỆ THỐNG TỦ GIAO NHẬN THÔNG MINH 12 NGĂN  
### *(SMART LOCKER BUSINESS · DIGITAL TWIN 3D & IOT WOKWI)*

**Giảng viên môn học:** `[Điền tên Giảng viên môn học]`  
**Nhóm sinh viên thực hiện:** Nhóm 04

| STT | Họ và tên | Mã số sinh viên | Vai trò | Phụ trách chính |
| :-: | :--- | :---: | :---: | :--- |
| **01** | **Nguyễn Trung Nguyên** | `[.........................]` | Trưởng nhóm | Frontend Web & Kết nối API |
| **02** | **Ngọc Hiếu** | `[.........................]` | Thành viên | Backend PHP, Thiết kế API & Cơ sở dữ liệu |
| **03** | **Phạm Vũ Lân** | `[.........................]` | Thành viên | Mô phỏng 3D (Digital Twin) |
| **04** | **Duy Quách** | `[.........................]` | Thành viên | Thiết kế Mạch phần cứng & Firmware ESP32 |

*TP. Hồ Chí Minh, ngày ... tháng ... năm 2026.*

</div>

---

> [!NOTE]
> File Word hoàn chỉnh có sẵn trang bìa đóng khung mẫu để bạn điền MSSV, chỉnh sửa và nộp in nằm tại: [BAO_CAO_DU_AN_SMART_LOCKER.docx](file:///e:/smart_locker_merge/smart_locker/BAO_CAO_DU_AN_SMART_LOCKER.docx)

---

## LỜI MỞ ĐẦU

Đồ án xây dựng hoàn chỉnh hệ thống **Smart Locker Business 12 ngăn** tích hợp 4 lớp đồng bộ theo thời gian thực:
1. **Web App Doanh nghiệp & Nhân viên** (`http://127.0.0.1:8000`)
2. **Backend PHP REST API Gateway + Bảo mật RBAC + AI phân tích nhiệt** (`api/*.php`, `supabase/schema.sql`)
3. **Bản sao số 3D Digital Twin & Quầy Kiosk cảm ứng** (`http://127.0.0.1:3001`)
4. **Mạch phần cứng ESP32 mô phỏng trên Wokwi** qua EMQX MQTT (`hardware/node_1..3/`)

---

## CHƯƠNG 1: TỔNG QUAN BÀI TOÁN & BẢNG PHÂN CÔNG NHIỆM VỤ

### 1.1. Mục tiêu đề tài
- **Giao nhận 2 lớp với Smart Prefix OTP:** Tự động tách OTP cho Shipper (chữ số đầu `1` đồ lạnh `<=10°C`, `2` đồ nóng `>=40°C`, `3` bưu kiện thường, dùng 1 lần) và OTP cho Người nhận.
- **12 ngăn đa nhiệt độ (`4 hàng × 3 cột`):** Cả 12 ngăn (`TỦ 01`–`TỦ 12`) hỗ trợ điều nhiệt **Nóng (`30–65°C`) / Lạnh (`2–19°C`) / Thường (mặc định `25°C`)**.
- **Kiểm soát truy cập theo doanh nghiệp (`Invite-Only`):** Chỉ tài khoản quản trị công ty (`ADMIN`) và nhân viên được mời qua email trong bảng `company_members` mới có quyền xem và thao tác tủ; tài khoản ngoài bị khóa ở cả API lẫn UI.
- **Giám sát mạch IoT & AI cảnh báo:** Theo dõi online/offline của 3 node ESP32 trên Wokwi qua MQTT (`broker.emqx.io`), tính tốc độ biến thiên nhiệt `dT/dt` và phát hiện rò rỉ nhiệt / hở cửa / dò mã OTP.

### 1.2. Bảng phân công nhiệm vụ chi tiết

| STT | Thành viên | Mã số sinh viên | Phụ trách | Chi tiết hạng mục & File thực hiện |
| :-: | :--- | :---: | :--- | :--- |
| **01** | **Nguyễn Trung Nguyên** *(Trưởng nhóm)* | `[................]` | **Frontend & Kết nối API** | - Thiết kế & lập trình giao diện Web (`index.php`, `dashboard.php`, `lockers.php`, `history.php`, `admin.php`, `members.php`, `settings.php`, `support.php`, `includes/layout.php`, `assets/css/webapp.css`).<br>- Kết nối Supabase Auth, cơ chế giữ phiên/cache `sessionStorage` + script inline chống nháy sidebar Admin (`assets/js/auth.js`, `supabase-client.js`).<br>- Kết nối toàn bộ API nghiệp vụ (`assets/js/api.js`, `admin.js`): tạo đơn, OTP, đồng bộ sự kiện thành viên, biểu đồ nhiệt Chart.js và bảng giám sát 3 mạch ESP32 + 12 tủ trực tiếp. |
| **02** | **Ngọc Hiếu** | `[................]` | **Backend & Thiết kế API** | - Thiết kế lược đồ CSDL 8 bảng + RLS (`supabase/schema.sql`) và Local Demo Store (`api/demo_store.php`).<br>- Xây dựng hệ thống PHP REST API (`api.php`, `api/bootstrap.php`, `auth.php`, `account.php`, `lockers.php`, `create_booking.php`, `verify_otp.php`, `kiosk.php`, `hardware.php`, `force_open.php`, `reset_locker.php`, `telemetry.php`, `cron_sweep.php`).<br>- Cài đặt RBAC, chặn tài khoản chưa mời (`has_locker_access`), Atomic PATCH (chống `409`), Smart Prefix OTP, Anti-Brute-Force (`423`), AI nhiệt học (`analyzeThermalHealth`), router bảo mật (`router.php`) và bộ test (`tests/`). |
| **03** | **Phạm Vũ Lân** | `[................]` | **Mô phỏng 3D (Digital Twin)** | - Xây dựng cảnh quan 3D 12 ngăn `4×3` bằng React Three Fiber / Three.js (`LockerScene.tsx`): cửa kính xoay `0°–90°`, hàng hóa, đèn LED, quạt quay & luồng khí nhiệt.<br>- Xây dựng màn hình cảm ứng Kiosk 3D (`TouchDisplay.tsx`, `touchscreen.ts`) nhập OTP & Quầy nước/đồ ăn vặt với icon FontAwesome 6.<br>- Lập trình Simulation Backend Node.js/TypeScript (`app.ts`, `thermal.ts`, `otp.ts`, `phpBridge.ts`, `mqttBridge.ts`) + 16 unit tests. |
| **04** | **Duy Quách** | `[................]` | **Thiết kế Mạch phần cứng & Firmware** | - Thiết kế sơ đồ nối dây 3 mạch ESP32 DevKitC V4 trên Wokwi (`hardware/node_1..3/diagram.json`, `hardware/README.md`).<br>- Lập trình firmware C++ non-blocking (`sketch.ino`, `libraries.txt`): đọc cảm biến nhiệt DS18B20 1-Wire bất đồng bộ (9-bit), quét công tắc cửa chống dội `millis()`, điều khiển Servo PWM, Relay làm lạnh và đồng bộ MQTT hai chiều (`broker.emqx.io:1883`). |

---

## CHƯƠNG 2: KIẾN TRÚC TỔNG THỂ HỆ THỐNG

```text
+--------------------+      HTTPS / REST JWT      +-------------------------------+
|  Web App Frontend  | <------------------------> |   PHP 8 API Gateway (:8000)   |
| (Nguyễn Trung      |                            |  (Ngọc Hiếu - api/*.php)      |
|  Nguyên)           |                            +---------------+---------------+
+--------------------+                                            |
                                                   cURL + Secret Key / Demo JSON
                                                                  v
+--------------------+      Socket.IO / REST      +-------------------------------+
|  Mô phỏng 3D Web   | <------------------------> | Simulation Backend & MQTT     |
|  (:3001 - Three.js)|                            | Bridge (Node.js - Phạm Vũ Lân)|
+--------------------+                            +---------------+---------------+
                                                                  |
                                                     EMQX MQTT (broker.emqx.io:1883)
                                                                  v
                                                  +-------------------------------+
                                                  |  3 Node ESP32 trên Wokwi      |
                                                  |  (Duy Quách - node_1..3)      |
                                                  +-------------------------------+
```

---

## CHƯƠNG 3: THIẾT KẾ CSDL, API & BẢO MẬT (NGỌC HIẾU)
- **8 bảng PostgreSQL/Supabase (`supabase/schema.sql`):** `profiles`, `lockers`, `bookings`, `telemetry_logs`, `alerts`, `company_members`, `support_tickets`, `audit_logs`, bật RLS trên các bảng nhạy cảm.
- **Bảo mật & Nghiệp vụ:**
  - `requireAuthUser()` phân quyền `ADMIN`, `SHIPPER`, `STAFF`, `RECEIVER`, chỉ mở khóa 12 tủ (`has_locker_access = true`) khi thuộc `company_members` (`INVITED`/`ACTIVE`) hoặc là `ADMIN`.
  - Conditional Atomic PATCH chống 2 người đặt trùng cùng 1 ngăn (HTTP `409 Conflict`).
  - Anti-Brute-Force khóa 60s khi nhập sai OTP 3 lần (HTTP `423 Locked`), `sweepExpiredBookings()` tự quét đơn quá hạn.
  - `analyzeThermalHealth()` tính `dT/dt` và `efficiency_score`, tự tạo cảnh báo `CRITICAL`/`WARNING` khi hở cửa hoặc PWM cao mà nhiệt không hội tụ.

---

## CHƯƠNG 4: GIAO DIỆN WEB & KẾT NỐI API (NGUYỄN TRUNG NGUYÊN)
- Hệ thống trang hoàn chỉnh cho cả **Người dùng** (`dashboard.php`, `lockers.php`, `history.php`, `settings.php`, `support.php`) và **Doanh nghiệp** (`admin.php`, `members.php`).
- Cache `sessionStorage` + script hydration tức thì ở `includes/layout.php` giữ sidebar quản trị ổn định khi chuyển tab, không nháy giao diện.
- Trang **Quản lý hệ thống & Mạch (`admin.php`)** hiển thị trạng thái kết nối Simulator/MQTT, 4 thẻ Node, bảng thông số 12 ngăn tủ theo thời gian thực, dialog điều khiển và biểu đồ Chart.js 4.

---

## CHƯƠNG 5: MÔ PHỎNG 3D DIGITAL TWIN (PHẠM VŨ LÂN)
- Mô hình 3D `4 hàng × 3 cột` (`TỦ 01`–`TỦ 12`) với bản lề cửa mượt, hiệu ứng dòng khí nóng/lạnh & quạt quay.
- Màn hình cảm ứng Kiosk 3D hỗ trợ chọn 12 ngăn và nhập OTP; quầy nước/đồ ăn vặt sử dụng icon FontAwesome 6.
- Mô hình vật lý nhiệt `SimpleThermalModel` tính quán tính nhiệt và tự động khóa cửa sau 30 giây nếu quên đóng.

---

## CHƯƠNG 6: THIẾT KẾ MẠCH PHẦN CỨNG & FIRMWARE WOKWI (DUY QUÁCH)
- 3 Node ESP32 (`node_1`: Ngăn `01–03`, `node_2`: Ngăn `04–06`, `node_3`: Ngăn `07–09`), mỗi ngăn nối 1 Servo PWM (`13/14/27`), 1 công tắc cửa (`32/33/25`), 1 DS18B20 (`16/17/18`) và Relay làm lạnh (`26/19/23`).
- Tối ưu đọc cảm biến DS18B20 bất đồng bộ 9-bit (`setWaitForConversion(false)`) kết hợp chống dội bằng `millis()`, rút ngắn độ trễ đồng bộ MQTT Wokwi ↔ 3D xuống **~199 ms**.

---

## CHƯƠNG 7: KIỂM THỬ & HƯỚNG DẪN CHẠY

### 7.1. Kết quả kiểm thử đã xác minh
- `php -l` trên toàn bộ file PHP: **0 lỗi cú pháp**.
- `node tests/auth.mjs`: **28 / 28 checks Pass**.
- `node tests/security.mjs`: **Pass**.
- `TEST_ADMIN_TOKEN=... node tests/api_smoke.mjs`: **8 / 8 checks E2E Pass** (gồm vòng đời tạo đơn -> `409` race -> Shipper OTP -> đóng cửa -> nhận hàng -> trống, trả đủ `12` tủ).
- `npm test` trong `simulation/`: **16 / 16 unit tests Pass** (gồm test `12` ngăn `4×3` và `12` ô chạm Kiosk).
- Đo thực tế độ trễ MQTT `node_1` -> Socket.IO `:3001`: **199 ms**.

### 7.2. Lệnh khởi chạy hệ thống
```powershell
cd e:\smart_locker_merge\smart_locker
.\start-demo.ps1
```
- Web App: `http://127.0.0.1:8000`
- Mô phỏng 3D: `http://127.0.0.1:3001`
- Wokwi: dán `diagram.json`, `sketch.ino`, `libraries.txt` từ `hardware/node_1..3` vào `https://wokwi.com/projects/new/esp32`.
