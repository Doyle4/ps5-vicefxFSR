<p align="right"><a href="README.md">English</a> · <b>Tiếng Việt</b> · <a href="docs/guide/user-guide.vi.pdf">Hướng dẫn PDF</a></p>

<p align="center">
  <img src="docs/readme/fsr4/banner.png" alt="ViceFX: FSR4 + frame generation cho GTA VI trên PS5. Hoàng hôn neon trên biển với hàng dừa, logo ViceFX, 1080p lên 1440p, 33 lên 100 FPS; FSR4-SOLIZ LITE, FSR 4.1.2, FSR3 x2 / x3 / x4, Payload Manager" width="100%">
</p>
<p align="center"><sub>Tên cũ <code>ps5-mvfg-fsr4</code>: link cũ vẫn dùng được.</sub></p>

> **Bản fork này (`fsr4`, của [windystrife](https://github.com/windystrife))** bổ sung **upscale FSR4**: **FSR4-SOLIZ LITE**,
> một model FSR4 nhẹ hơn do windystrife tự train cho PS5 thường, và bản **FSR 4.1.2** đầy đủ, cả hai đều được gắn vào những gì
> ps5-mvfg vốn đã có - xem mục [FSR4 trong bản fork này](#fsr4-trong-bản-fork-này) bên dưới. Bản fork được xây dựng trên
> **[ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg) của [Swordpdf](https://github.com/Swordpdf)** (GPL-3.0): phần
> payload, frame generation dựa trên motion vector, menu trong game (dòng chân trang của các bản build F4 ghi "MENU BY WINDYSTRIFE" theo
> ý muốn của chủ sở hữu - còn thiết kế và code của menu là của Swordpdf) cùng mọi thứ bên dưới, kèm công sức của những người đóng góp.

<p align="center"><a href="https://www.paypal.com/cgi-bin/webscr?cmd=_xclick&business=tungnt.rec%40gmail.com&item_name=Coffee%20for%20ViceFX&currency_code=USD"><img src="https://img.shields.io/badge/PayPal-buy%20me%20a%20coffee-00457C?style=for-the-badge&logo=paypal&logoColor=white" alt="Mời mình một ly cà phê qua PayPal (tungnt.rec@gmail.com)"></a><br><sub>Thấy phần FSR4 hay thì mời windystrife một ly cà phê nhé: PayPal <b>tungnt.rec@gmail.com</b></sub></p>

<p align="center"><img src="docs/readme/fsr4/x3-sunset-soliz.jpg" alt="GTA VI chụp trên PS5 thường lúc hoàng hôn: một chiếc bán tải màu cam vàng có sọc bên hông đỗ cạnh đường, hàng cọ và những cây lớn nổi bật trên nền trời hồng cam, biển phía sau một dải chắn bê tông, minimap của game ở góc dưới bên trái. Thanh thông số của payload ở phía trên ghi FRAME 115.6, REAL 39.2, GEN 76.4, GPU 89 %, UPS FSR4-SOLIZ 1080p to 1440p, OUT HDR 10-BIT." width="100%"></p>
<p align="center"><sub>GTA VI trên PS5 thường lúc hoàng hôn với <b>FSR4-SOLIZ LITE</b> 1080p → 1440p và frame generation FSR3 x3,
HDR: 39.2 fps thật + 76.4 khung hình tạo thêm = 115.6 trên màn hình. Đây là một khung hình tạo thêm, chụp từ xa, giữ nguyên
minimap của game và thanh thông số của payload như lúc hiển thị.</sub></p>

<p align="center">
  <a href="https://github.com/Swordpdf/ps5-mvfg/releases/latest"><img src="https://img.shields.io/github/v/release/Swordpdf/ps5-mvfg?style=flat-square&color=ff2fd6&label=release" alt="Bản phát hành mới nhất"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0-965aff?style=flat-square" alt="Giấy phép: GPL-3.0"></a>
  <img src="https://img.shields.io/badge/PS5%20%C2%B7%20PS5%20Pro-jailbroken-2ee6ff?style=flat-square" alt="PS5 và PS5 Pro đã jailbreak">
  <a href="https://github.com/Swordpdf/ps5-mvfg/actions/workflows/host-checks.yml"><img src="https://img.shields.io/github/actions/workflow/status/Swordpdf/ps5-mvfg/host-checks.yml?branch=main&style=flat-square&label=host%20tests" alt="Kiểm thử trên host"></a>
</p>

**ps5-mvfg** thêm frame generation cho game PS5 trên máy PS5 hoặc PS5 Pro đã jailbreak: **40 → 120 fps** trên màn 120 Hz,
**30 → 60** trên màn 60 Hz. Bộ tạo khung hình riêng của nó, **MOTION**, dựng các khung hình xen giữa từ chính motion
vector và depth (độ sâu) của game, đúng những đầu vào mà frame generation của FSR 3 và DLSS sử dụng. Nội suy khung hình **FSR 3.1** của AMD
và **LSFG của Lossless Scaling** (với `Lossless.dll` của riêng bạn) cũng chỉ cách một dòng trong menu.

Mọi thứ đều chỉnh từ menu trong game, sau lần gửi payload đầu tiên thì không cần đến PC nữa, và toàn bộ dự án là mã nguồn mở
theo giấy phép GPL-3.0.

## Điểm nổi bật

| Tính năng | Bạn được gì |
|---|---|
| ⚡ **Ba bộ tạo khung hình, mỗi lần chơi một bộ** | **MOTION** (dùng motion vector và depth của game), **FSR3** (optical flow + nội suy khung hình của AMD FidelityFX FSR 3.1) và **LSFG** (LSFG 3.1 của Lossless Scaling, với `Lossless.dll` của riêng bạn). Hàng Generator chọn bộ cho lần mở game sau. |
| ✦ **Hình sạch ở những chỗ quan trọng** | HUD và menu được lấy từ khung hình thật thông qua mask chính xác của lớp UI riêng của game. Character guard giữ cho nhân vật không bị ghosting (bóng ma), còn menu, lúc tạm dừng và lúc camera chuyển cảnh thì hiện khung hình thật. |
| ☰ **Menu ngay trong game** | **L1 + R1 + touchpad**, hoặc các nút bạn chọn ở Tuning > Menu button. Preset, chế độ, làm nét và màu sắc, upscale và bản vá game, tất cả chỉnh ngay khi đang chơi. |
| ▦ **Upscale theo ý bạn** | Trên Pro: PSSR ở 35 % hoặc TAA của chính game. Xuất 1440p hoặc 4K, render 1440p / 1080p / 720p đổi ngay khi đang chơi, và độ chi tiết texture tự đi theo độ phân giải render. |
| ⚙ **Bản vá game có sẵn** | Frame rate và xuất 120 Hz, tắt motion blur, vignette, viền tối màn hình, depth of field và lens flare (bật sẵn theo mặc định), bóng đổ nhẹ hơn trên PS5 thường (thêm thời gian GPU cho frame generation), bỏ qua logo intro, mùa theo story mode hoặc thời tiết động, field of view (góc nhìn) và bản sửa lỗi khi đóng game, cộng thêm file của [VI-Patch](#vi-patch-trong-menu) và các bản vá XML PS Patch System của riêng bạn. Không cần cài PS Patch System. |
| ★ **Một file, chạy mọi firmware** | Một ELF dùng chung cho PS5 và PS5 Pro. Một auto-launcher chạy thường trú sẽ kích hoạt ở mỗi lần mở game, và firmware nào chưa có dòng riêng thì chạy theo công thức chung. |
| ▤ **Overlay thông số** | fps thật và fps tổng, nhiệt độ CPU và GPU, mức dùng CPU, xung GPU, quạt và công suất APU. |
| ≋ **Điều khiển quạt ngay trong payload** | **Tuning → Fan** (tinh chỉnh → quạt): mức nhiệt mà quạt bắt đầu tăng tốc, `AUTO` (mức 77 °C mặc định của máy) hoặc 70 / 65 / 60 / 55 / 50 °C. Không cần công cụ nào khác. |

## FSR4 trong bản fork này

Bản fork chỉ thêm một thứ, **upscale FSR4**, thay cho pass TAA của chính game (các dispatch TAA của game bị bỏ qua
khi FSR4 chạy). Mọi thứ khác của ps5-mvfg vẫn giữ nguyên, và đã được chỉnh để chạy cùng nó. Số liệu đo trên **PS5 thường** (GTA VI
01.002.001, HDR, render 1920x1080 → xuất 2560x1440 trừ khi có ghi chú khác), tháng 12 năm 2026.

<p align="center"><img src="docs/readme/fsr4/f7-x3-pickup.jpg" alt="Chụp trên PS5 thường với F7: một chiếc bán tải màu cam vàng có sọc bên hông đỗ trên đường, dưới hàng cọ và bầu trời xanh có mây. Thanh thông số của payload ở phía trên ghi FRAME 99.9, REAL 33.3, GEN 66.6, GPU 100 %, UPS FSR4-SOLIZ 1080p to 1440p, OUT HDR 10-BIT. Ảnh là một khung hình do FSR3 tạo ra, khung thứ hai trong hai khung theo sau một khung thật" width="100%"></p>
<p align="center"><sub>F7 trên PS5 thường: FSR4-SOLIZ 1080p → 1440p với frame generation FSR3 x3, 33.3 fps thật + 66.6 tạo thêm
= 99.9 trên màn hình. Một khung hình tạo thêm, chụp từ xa, kèm thanh thông số của payload như lúc hiển thị.</sub></p>

### Có gì mới trong F8 (17 tháng 12 năm 2026)

**Có gì mới ✨**

* ✅ Vẫn đủ FSR4: FSR4-SOLIZ LITE, FSR4 FULL, 720p → 4K bằng model Ultra Performance của FSR4, Native AA, cùng frame generation MOTION / FSR3 x2 – x4. Mọi thứ dưới đây là thêm vào
* ⚡ LSFG chạy cùng FSR4: LSFG 3.1 của Lossless Scaling là bộ tạo khung hình thứ ba (hàng Generator: MOTION / FSR3 / LSFG), chạy ở Output 1440p lẫn 4K, nên render 1080p → 2160p cũng dùng được. Tự mang `Lossless.dll` của bạn (Lossless Scaling 3.2.2.0) và chép vào `/data/ps5-lsfg/`: xem [LSFG (Lossless Scaling)](#lsfg-lossless-scaling). Không file nào của ViceFX kèm DLL này
* 🔁 Mỗi lần chơi một bộ tạo khung hình: hàng Generator chọn bộ cho lần mở game sau (khởi động lại game để áp dụng), các bộ còn lại không được nạp, nhờ vậy còn bộ nhớ cho LSFG và Output 4K (`f4o-live` trong Settings trả lại hàng đổi ngay như cũ)
* 🔛 Chọn FSR3 hoặc LSFG sẽ tự bật lại hàng Frame gen
* 🧩 Gộp ViceTuner (HSgod): trang LOOK & WORLD với 16 look (Vice City Neon, Filmic Cinema, Neo-Noir B&W, ...), Saturation, Exposure, Warmth, Bloom, Film grain và Lens effects, đổi ngay khi chơi
* 🧩 Gộp VI-Patch (ZiZc3): trang menu riêng chạy file VI-Patch của bạn theo từng hàng (First person, Freecam, Gyro aim, Play as Mandy / Vicky, No clothing, ...), có kiểm chỗ trống cho code để frame generation vẫn vừa
* 🔎 File VI-Patch được nhận ra từ 5 hàng bất kỳ, kể cả file cũ
* 🎮 Trainer bốn trang: PLAYER (God mode, Never wanted, Wanted level, Heal, Infinite stamina, Run speed, Invisible, Super jump), WEAPONS (Infinite ammo, Refill ammo, ba bộ vũ khí), VEHICLE và WORLD
* 🚗 Gọi 16 loại xe: xe nào cũng đứng bằng bánh ngay trước mặt bạn (ô tô 9 m, xe máy 4 m, trực thăng 16 m, máy bay 35 m); Repair, Vehicle god mode, Flip upright
* 🌦️ WORLD: Hour, Freeze time, Weather, Season, Slow motion, Traffic, Pedestrians, To map waypoint và bốn chỗ đã lưu
* 🧭 Thêm hàng trainer: Go to place (16 điểm; tên lấy từ Menyoo, MIT), No ragdoll, Ignored by police / everyone, Top speed xe +25 / +50 / +100 %, Seatbelt và Wash
* 🌧️ Mưa ra mưa, đúng mức từng hàng: DRIZZLE / RAIN / SHOWER / THUNDERSTORM đặt lượng mưa của chính game (0.40 / 0.60 / 0.20 / 1.00)
* 🟣 PS5 Pro: frame generation chạy lại (module FSR4 nằm đầu pool lúc khởi động; issue #5, #12), và máy Pro ở chế độ TAA chọn được FSR4 ở trang Upscaling
* 🧷 Frame gen không chạy khi render 1440p (báo trên FW 10.01): hàng Frame gen giờ ghi ON: NEEDS 1080P thay vì im lặng, và phần help nói cần đổi gì
* 🌴 Giao diện menu mới: màu Vice City, trời hoàng hôn, sao, mặt trời kẻ sọc và hàng dừa
* 🔭 Field of view 70–140 %, đổi ngay
* 🏔️ Quality lock và LOD lock: game thôi hạ chất lượng bóng khi đánh nhau và hạ tầm nhìn khi chạy nhanh
* 🕹️ Nút mở menu: L1 + R1 + touchpad, giữ 1 giây, L3 + R3 hoặc giữ L3 + R3
* △ Nút Tam giác mở Trainer từ bất kỳ trang menu nào
* 👣 Sửa bóng cho MOTION x2 (issue #4), bật sẵn: bóng xe và người đang di chuyển không còn nhảy qua lại trên khung tạo ra (`noshadowfade` trong Settings tắt nó)
* 🎯 Tắt Frame gen? Game lại tự giữ nhịp khung hình, không qua bộ giới hạn của mình (issue #6)
* ☀️ FSR4 ở HDR bớt nhấp nháy (issue #6): độ sáng đứng yên khi cảnh đứng yên và chỉ đổi khi cảnh thật sự đổi; khi đổi, history của FSR4 đổi theo; khung game bỏ qua không còn gây chớp; Sharpness để yên các điểm sáng HDR
* 🔍 Focus (L3 + R3) giữ FSR4 và preset Color (issue #11): game không còn quay về hình TAA của nó khi focus
* 📊 Overlay position (Tuning): TOP / BOTTOM / AUTO, đổi ngay. Thanh stats không còn nhảy xuống dưới vì file cài đặt của OnionHEN Mod khi OnionHEN Mod không chạy
* 🌙 Bớt hạt ban đêm: Sharpness giờ dịu lại chỗ game render ít sáng (phố tối), còn đèn, cửa sổ và ban ngày vẫn sắc như trước
* 📜 Bản vá XML của bạn: mục nào không dùng được thì ẩn đi, và log loader ghi lý do
* 🏷️ Tên mới, ViceFX: logo, tên và icon trong Payload Manager, các link trỏ về windystrife/ps5-vicefx (link ps5-mvfg-fsr4 cũ vẫn dẫn về đây)
* 📦 Nguồn cho PS5 Payload Manager: `https://raw.githubusercontent.com/windystrife/ps5-vicefx/main/repo.json`

**Đã biết ⚠️**

* Trainer, Look & world và trang VI-Patch là tính năng thử nghiệm: chỉ story mode trên 01.002.001, nên hãy chép save trước
* VI-Patch: tự mang `PPSA38500.xml` của bạn (bản mod này không kèm gì của VI-Patch). Bật nhiều mục code của nó thì frame generation có thể không vừa: hàng Code room khi đó ghi NO ROOM
* Season đổi trong vài phút, và không đổi khi nhiệm vụ đang giữ thời tiết
* Đừng chạy ViceTuner cùng payload này: cả hai cùng hook flip, tay cầm và màn hình
* Quality lock và LOD lock tốn thời gian GPU; với LOD lock game có thể khựng 1–2 giây khi lái xe
* Ban đêm đèn toả to hơn với FSR4 so với TAA của game ở 1080p: FSR4 (model của AMD cũng như SOLIZ) giữ độ sáng của đèn nhỏ, TAA làm đèn tối đi càng nhiều khi render càng thấp, và bloom của game chạy sau upscaler
* Dây điện và lá mảnh trên nền trời sáng vẫn lấp lánh ở render 1080p (TAA của game cũng vậy); render 1440p làm chúng dịu lại
* Trong Focus (L3 + R3) frame generation tạm dừng (chỉ khung thật) và tự chạy lại chưa tới một giây sau. Waink It dùng chung bản sửa Focus nhưng chưa kiểm trên máy
* FSR3 X3 / X4 giữ Output ở 1440p (4K + x3 thiếu khoảng 50 MB bộ nhớ trên PS5 thường); ở Output 4K, FSR3, MOTION và LSFG chạy x2
* LSFG tạo một khung cho mỗi khung thật (x2), chỉ từ hình ảnh: HUD và các cạnh chuyển động nhanh có thể nhoè hơn một chút so với MOTION hay FSR3
* Không có `Lossless.dll` trong `/data/ps5-lsfg/`: lượt chơi LSFG chỉ có khung thật (lượt đó không nạp MOTION) và phần trợ giúp của hàng Generator nhắc chép DLL. Chép DLL vào, hoặc chọn MOTION / FSR3 rồi khởi động lại game
* Đổi bộ tạo khung hình cần khởi động lại game
* Bản sửa PS5 Pro chưa kiểm trên máy Pro (ở đây không có máy Pro)
* Sửa bóng MOTION x2 mới kiểm trên máy host, chưa chạy dài trên máy

### Có gì mới trong F7c (13 tháng 12 năm 2026)

**FSR4 FULL ở 720p → 4K giờ chạy model Ultra Performance của chính FSR4.** Cho đến F7b, FSR4 FULL dùng model Quality của FSR4 ở
mọi cặp độ phân giải. Model Quality được làm cho mức khoảng 1.5x; ở 720p → 4K (3.0x) hình bị vỡ thành các khối 3x3 và nhấp nháy khi camera
di chuyển, rồi ổn định lại khi camera đứng yên. Bản thân FSR4 chuyển sang model Ultra Performance ở mức 3.0x, và
F7c cũng làm y như vậy cho cặp này (Native AA vốn đã chạy model Native AA của FSR4). Mọi cặp khác và mọi network FSR4-SOLIZ
vẫn giữ nguyên như F7b.

| FSR4 FULL 720p → 4K, so với FSR 4.1.2 trên PC, trên các khung hình GTA VI | Sai số | Độ nhấp nháy |
|---|---|---|
| F7b (model Quality) | 2.24 | 2.36 |
| **F7c (model Ultra Performance)** | **0.89** | **0.51** |
| FSR4-SOLIZ 720p → 4K (không đổi) | 1.00 | 0.55 |
| Bản thân FSR 4.1.2 | - | 0.59 |

Đã kiểm tra trên PS5 thường với F7c: FSR4 FULL 720p → 4K khi đang đi bộ, 36.5 fps, lá cọ, dây điện và các đường cạnh đều liền lạc.

**FSR4-SOLIZ LITE chọn network theo từng cặp độ phân giải** (ra mắt lần đầu trong F7b, cùng ngày). FSR4-SOLIZ được train
lại trên khung hình GTA VI, riêng cho từng cặp, và F7c chỉ giữ network mới ở những chỗ nó thắng network của F7: thước đo là sai số so với FSR 4.1.2 trên các khung hình GTA VI không dùng để train (càng thấp càng
sát). Frame generation chỉ chạy khi render từ 1080p trở xuống.

| Render → Xuất | Network trong F7c | So với network của F7 | Frame generation |
|---|---|---|---|
| 1080p → 1440p (Quality) | của F7, không đổi | network mới lệch xa FSR 4.1.2 hơn 4 % | x2 / x3 / x4 |
| 720p → 1440p (Performance) | của F7, không đổi | ngang nhau | x2 / x3 / x4 |
| 1440p → 1440p (Native AA) | **mới** | **sát hơn khoảng 21 %** với FSR 4.1.2 | không có (render trên 1080p: chỉ khung hình thật) |
| 1080p → 4K | **mới** | **sát hơn khoảng 7 %** | chỉ x2 |
| 1188p / 1116p → 4K (độ phân giải render lúc khởi chạy) | **mới**, chính là network 1080p → 4K | - | không có (render trên 1080p) |
| 720p → 4K | **mới** | **sát hơn khoảng 29 %**: hết lốm đốm trên tóc, mép bàn tay và sơn xe | chỉ x2 |
| 1440p → 4K | của F7, không đổi | network mới lệch xa hơn 6-20 % | không có (render trên 1080p) |

Đã kiểm tra trên PS5 thường (F7b, cùng các network này): x3 ở 1080p → 1440p (32.6 thật + 66.2 tạo thêm = 98.8 fps),
Native AA ở 1440p (33.3 fps, không frame generation), 1080p → 4K (37.2 fps) và 720p → 4K (41.0 fps), các lần chạy 4K
đều tắt frame generation.

**Frame generation FSR3 nhẹ hơn** (ra mắt lần đầu trong F7b). Bước UI motion của nó bỏ qua các ô màn hình có UI không di chuyển: **0.43 → 0.09 ms**
mỗi khung hình thật ở x3 trên PS5 thường, kết quả vẫn như cũ (các bộ đếm khớp với khi tìm toàn bộ). Tính năng này bật sẵn theo mặc định;
`/data/ps5-fg-uimo-full` (Settings, dòng chẩn đoán *uimo-full*, áp dụng ngay) đưa chế độ tìm toàn bộ trở lại. Dòng các bước FSR3
trong log FSR4 có thêm hai timestamp GPU (pyramid, UI motion). Thời gian của một block FSR3 giờ được chia như sau, ở x3:
hai lần resolve (một lần là khung hình tạo thêm) ~4.4 ms, phần mở đầu (làm nét, motion vector, optical flow, HUD) 0.47 ms,
phần copy 0.19 ms, pyramid 0.10 ms, UI motion 0.09 ms.

**Quạt, chỉnh ngay trong menu của payload** (có trong ELF từ F7): **Tuning → Fan** đặt mức nhiệt mà quạt bắt đầu tăng
tốc, `AUTO` (mức 77 °C của máy) hoặc từ 70 đến 50 °C. Khi xuất 1440p hoặc 4K, GPU chạy hết công suất; 65 °C là điểm khởi đầu tốt.

### Xuất 4K so với game nguyên bản (13 tháng 12 năm 2026)

**Khi xuất 4K, FSR4-SOLIZ LITE từ 1080p nét hơn game nguyên bản, mà còn được thêm khoảng 10 fps.** "Nguyên bản"
là hình ảnh của chính game ở Output 1440P: game render 1440p với TAA của nó rồi tự scale lên 4K. Mọi ảnh
bên dưới đều là một khung hình với camera đứng yên, chụp trên PS5 thường bằng *Capture comparison* của F7c, Sharpness OFF (không
RCAS) ở tất cả các ảnh.

**[Mở trang so sánh đầy đủ](https://windystrife.github.io/ps5-mvfg-fsr4-compare/)**: mọi khung hình của bộ ảnh này ở bản gốc (lossless, 4K), khung A|B kéo được, phóng 1:1 và 2:1 ở mười chỗ, kèm fps và thời gian GPU của từng nguồn.

<p align="center"><img src="docs/readme/fsr4/vs-shipped-4k.jpg" alt="Bốn ô 400 x 225 cắt ở tỉ lệ 1:1 từ cùng một khung hình 4K: một bảng quảng cáo, một biển báo đường, logo trên xe tải và một khuôn mặt. Các cột: game nguyên bản (1440p gốc, 28.5 fps), GAME TAA 1080p lên 4K (39.7 fps), FSR4-SOLIZ LITE 1080p lên 4K (38.2 fps), FSR 4.1.2 1080p lên 4K (32.8 fps)" width="900"></p>

| Upscaler | Render → 4K | fps | Thời gian GPU của upscaler | Độ nét cạnh so với nguyên bản |
|---|---|---|---|---|
| Game nguyên bản (Output 1440P) | 1440p, game tự scale lên 4K | 28.5 | - | ×1.00 |
| GAME TAA | 1440p | 25.3 | nằm trong thời gian khung hình của game | ×1.22 |
| FSR4-SOLIZ LITE | 1440p | 31.1 | 4.61 ms | ×1.49 |
| FSR 4.1.2 | 1440p | 27.4 | 8.79 ms | ×1.59 |
| GAME TAA | 1080p | 39.7 | nằm trong thời gian khung hình của game | ×0.85 |
| **FSR4-SOLIZ LITE** | **1080p** | **38.2** | 4.41 ms | **×1.15**, nét hơn ở cả 10 trên 10 vị trí (×1.05 đến ×1.42) |
| FSR 4.1.2 | 1080p | 32.8 | 8.59 ms | ×1.40 |
| GAME TAA | 720p | 39.9 | nằm trong thời gian khung hình của game | ×0.56 |
| FSR4-SOLIZ LITE | 720p | 40.0 | 4.43 ms | ×0.74 |
| FSR 4.1.2 (model Ultra Performance, F7c) | 720p | 38.0 | 8.59 ms | ×1.14 |

- Từ 1440p, FSR4-SOLIZ LITE còn nhanh hơn cả TAA của chính game ở cùng độ phân giải render (31.1 so với 25.3 fps): khi
  xuất 4K, nó thay chỗ một pass TAA mà game phải tốn nhiều hơn cả chi phí của network.
- Các dòng 1080p và 720p nằm quanh 40 fps vì máy chạy xuất 120 Hz với khóa 40 fps. Frame generation
  cộng thêm lên trên mức đó (x2 khi xuất 4K, với render từ 1080p trở xuống).
- Độ nét cạnh là trung bình |Laplacian| của độ sáng (luma) trên toàn khung hình; các "vị trí" là mười ô 480×270 trên biển hiệu, xe hơi, một chiếc
  RV, một khuôn mặt và mặt đường lát. Chỉ số này cũng tăng khi có răng cưa và khi làm nét, nên hãy nhìn ảnh trước khi tin vào một
  con số: ở đây thì ảnh và số liệu khớp nhau.

<p align="center"><img src="docs/readme/fsr4/split-4k-shipped-soliz.jpg" alt="GTA VI trên PS5 thường, cùng một khung hình tĩnh ở một góc phố khi xuất 4K, chia đôi ở giữa: bên trái là game nguyên bản (1440p gốc, game tự scale lên 4K, 28.5 fps), bên phải là FSR4-SOLIZ LITE 1080p lên 4K (4.41 ms, 38.2 fps), cả hai đều tắt Sharpness" width="100%"></p>

| Upscaler (Upscaling > Upscaler) | Là gì | Chi phí GPU (PS5 thường) |
|---|---|---|
| ✦ **FSR4-SOLIZ LITE** | Một model FSR4 nhẹ hơn, **do windystrife train** sao cho vừa với thời gian GPU và bộ nhớ của PS5 thường: 1080p → 1440p (Quality), 720p → 1440p (Performance), native AA ở 1440p, hoặc 1440p / 1080p / 720p → 4K. | ~2.3 ms mỗi khung hình (1080p → 1440p), ~4.4 ms (→ 4K) |
| ✦ **FSR 4.1.2** | Model FSR4 kích thước đầy đủ, cho hình nét nhất khi còn dư thời gian GPU. Được dựng khi bạn chọn nó, nằm gọn trong cùng phần bộ nhớ đó. | ~4.2 ms mỗi khung hình (1080p → 1440p), ~8.6 ms (→ 4K) |

**Nét hơn TAA của game khi render cùng độ phân giải.** Cùng một khung hình tĩnh khi xuất 4K (F7c, 13 tháng 12 năm 2026),
tắt Sharpness ở mọi ảnh: từ 1080p, FSR4-SOLIZ LITE giữ độ nét cạnh bằng **×1.36** so với GAME TAA trên toàn
khung hình và ×1.15 đến ×1.48 ở mười vị trí trên biển hiệu, xe cộ và một khuôn mặt; FSR 4.1.2 là ×1.66. Từ 1440p thì nó đạt ×1.22 so với
GAME TAA và nhanh hơn 5.8 fps. Cột đầu tiên của mỗi ảnh là game nguyên bản (1440p gốc).

<p align="center"><img src="docs/readme/fsr4/zoom-4k-1080.jpg" alt="Các ô phóng to của một cái cây trên nền trời và nền sỏi khi xuất 4K: game nguyên bản (1440p gốc, 28 fps), GAME TAA 1080p lên 4K (40 fps), FSR4-SOLIZ LITE 1080p lên 4K (4.41 ms, 38 fps) và FSR 4.1.2 1080p lên 4K (8.59 ms, 33 fps), tắt Sharpness" width="100%"></p>

<p align="center"><img src="docs/readme/fsr4/zoom-4k-1440.jpg" alt="Cùng các ô đó, từ 1440p lên 4K: game nguyên bản (28 fps), GAME TAA 1440p lên 4K (25 fps), FSR4-SOLIZ LITE 1440p lên 4K (4.61 ms, 31 fps) và FSR 4.1.2 1440p lên 4K (8.79 ms, 27 fps), tắt Sharpness" width="100%"></p>

**Chụp trên máy ngay khi đang chơi** (một khung hình thật lúc đang mở menu, do chính payload chụp): FSR4-SOLIZ LITE
1080p → 1440p với frame generation FSR3, 37 fps thật / 52 fps tổng, Sharpness MED, Color CINEMA, HDR được tonemap về SDR để đưa lên
trang này.

<p align="center"><img src="docs/readme/fsr4/in-game-shot.jpg" alt="GTA VI trên PS5 thường: một chiếc bán tải màu cam trước hai chiếc thuyền đặt trên rơ-moóc dưới những tán cây lớn, bên phải đang mở trang Upscaling của menu trong game: Upscaler FSR4-SOLIZ, Output 1440P, Render resolution 1080P, 37 khung hình thật và 15 khung hình tạo thêm, HDR 10-bit" width="100%"></p>

**Xuất 1440p và 4K, khoảng 30 fps, quạt kêu to hơn.** FSR4 chạy được ở cả **Output 1440P** lẫn **Output 4K**. Ở mức nào
thì bản thân game cũng chỉ ra khoảng 30 fps trên PS5 thường (đo được 33–39 fps thật; frame generation nâng con số hiển thị lên 52–69),
và GPU chạy hết công suất. **Hãy tăng quạt** trước khi chơi lâu, ngay trong menu của payload này:
**Tuning → Fan**, rồi chọn mức nhiệt thấp hơn (65 °C là điểm khởi đầu tốt; 50 °C là mát nhất và ồn nhất). Lựa chọn này
được giữ cho lần mở game sau, và `AUTO` trả máy về đường cong quạt mặc định của nó. (*Toolbox → System & Hardware → Fan control* của [OnionHEN Mod](#nên-dùng-kèm-onionhen-mod)
cũng làm việc tương tự; chỉ dùng một trong hai, đừng dùng cả hai.)

**Thêm ảnh từ máy**, chụp cùng cách khi đang chơi (FSR4-SOLIZ LITE 1080p → 1440p, frame generation FSR3,
Color CINEMA, HDR được tonemap về SDR). Khi mở menu và có thanh thông số ở trên - thanh này là overlay của
[OnionHEN Mod](#nên-dùng-kèm-onionhen-mod), do ShellUI vẽ đè lên game, nên nó được vẽ lại lên các
ảnh này theo đúng chữ và màu mà OnionHEN Mod hiển thị lúc đó:

<p align="center"><img src="docs/readme/fsr4/gallery/ui-main-page.jpg" alt="Một con đường đắp ven mặt nước lúc hoàng hôn với một hàng xe, đang mở trang Main của menu trong game: Mode UNLOCK FG 120HZ, Frame gen ON, Generator FSR3, Sharpness MED, Color CINEMA; thanh thông số của OnionHEN Mod ở trên cùng" width="49%"> <img src="docs/readme/fsr4/gallery/ui-upscaling-page.jpg" alt="Người lái ngồi sau tay lái bên trong xe, đang mở trang Upscaling của menu trong game: Upscaler FSR4-SOLIZ, Output 1440P, Render resolution 1080P; thanh thông số của OnionHEN Mod ở trên cùng" width="49%"></p>

Khi đóng menu (thanh của OnionHEN Mod vẫn nằm trên cùng, giống như trên TV). Hai ảnh cuối là khung hình **do FSR3 tạo ra**, không
phải do game render:

<p align="center"><img src="docs/readme/fsr4/gallery/clean-pickup-sunset.jpg" alt="Một chiếc bán tải Vapid màu cam cạnh một chiếc xe tải đen bên lề đường, cây cối và đường chân trời thành phố dưới bầu trời hoàng hôn; thanh thông số của OnionHEN Mod ở trên cùng" width="49%"> <img src="docs/readme/fsr4/gallery/clean-causeway.jpg" alt="Một con đường chạy dọc mặt nước nhìn từ trên cao, xe cộ đang chạy về phía cây cầu, một nhà máy điện và thành phố ở phía xa; thanh thông số của OnionHEN Mod ở trên cùng" width="49%"></p>
<p align="center"><img src="docs/readme/fsr4/gallery/clean-sunset-generated.jpg" alt="Một khung hình do FSR3 tạo ra: xe hơi và một chiếc thuyền trên rơ-moóc dọc bờ biển, mặt trời lặn sau hàng cây và một cầu vượt; thanh thông số của OnionHEN Mod ở trên cùng" width="49%"> <img src="docs/readme/fsr4/gallery/clean-bridge-generated.jpg" alt="Một khung hình do FSR3 tạo ra: một hàng xe trên con đường ven bờ cạnh một cây cầu vượt, nắng xuyên qua hàng cây; thanh thông số của OnionHEN Mod ở trên cùng" width="49%"></p>

### Gắn vào những gì ps5-mvfg đã có

- **Trang Upscaling:** FSR4-SOLIZ và FSR 4.1.2 nằm ở dòng Upscaler; Output 1440P / 4K và Render 1440p / 1080p /
  720p đổi ngay khi đang chơi, còn các profile khởi chạy PERF 1080P / PERF 720P mở game ngay ở độ phân giải render đó.
- **Frame generation:** MOTION hoặc FSR3 chạy song song với FSR4, mỗi khung hình thật được theo sau bởi một khung hình tạo thêm ở **UNLOCK FG 120HZ**
  hoặc **30→60** (block FSR3 ~1.9–2.4 ms). Với Frame gen **ON**, 40 LOCK 120HZ không tạo khung hình nào: hai khung tạo thêm không
  vừa bộ nhớ của PS5 thường khi đã có các cặp 4K của FSR4. **ON X3** và **ON X4** dọn chỗ cho chúng ở Output 1440P
  ([xem bên dưới](#tạo-nhiều-khung-hình-on-x3--on-x4)).
- **Sharpness và Color & contrast** chạy ở bước cuối của pass FSR4, trước phần hậu kỳ (post) và tonemap của game, nên
  HUD giữ nguyên màu: RCAS 0.30 ms, phần màu cộng thêm +0.05 ms.
- **Game TAA under FSR4** (trang Upscaling, thử nghiệm): SKIP bỏ qua TAA của chính game ở những khung hình mà FSR4 upscale
  (khoảng 1.4 ms GPU). Alpha của nó vẫn giữ giá trị cũ, và TAA sẽ bị ghosting thoáng qua khi chạy lại. Áp dụng ngay.
- **Các dòng Capture** ở trang Upscaling (*Capture comparison*, *frame gen set*) lưu những ảnh đang hiển thị
  vào `/data/ps5-fg-compare/` để so sánh giống như các ảnh trên trang này.

Bộ nhớ trên PS5 thường là giới hạn cứng: FSR4 giữ một vùng đặt trước 286 MiB dùng chung cho cả hai model, pool của MOTION là 178 MiB, và
game luôn giữ ít nhất 80 MiB trống. Tất cả đều được kiểm tra lúc khởi chạy; nếu có gì không vừa, log FSR4 sẽ ghi lý do
và tính năng đó sẽ không được bật.

<p align="center"><img src="docs/readme/fsr4/menu-upscaling.jpg" alt="Chụp trên máy: trang Upscaling của menu trong game bên cạnh một chiếc bán tải Vapid màu cam và một chiếc 4x4 màu đen lúc hoàng hôn. Upscaler FSR4-SOLIZ, Output 1440P, Render resolution 1080P, Texture detail AUTO, ba dòng capture; thanh thông số của OnionHEN Mod ở trên cùng" width="88%"></p>

### Tạo nhiều khung hình: ON X3 / ON X4

Dòng **Frame gen** ở trang Main (trang chính) có các lựa chọn **OFF / ON / ON X3 / ON X4**, được đọc ở lần mở game sau. ON là x2 (một khung hình tạo thêm
sau mỗi khung hình thật); **ON X3** cho phép tối đa hai, **ON X4** tối đa ba. FSR3 tạo các khung hình bổ sung (Generator
FSR3); MOTION chỉ giữ một.

<p align="center"><img src="docs/readme/fsr4/in-game-x3.jpg" alt="Chụp trên PS5 thường với F7: một chiếc muscle car màu vàng và một chiếc coupe tối màu trên con đường đắp băng qua biển, đường dây điện và mây. Thanh thông số của payload ở phía trên ghi FRAME 101.7, REAL 34.5, GEN 67.2, GPU 100 %, UPS FSR4-SOLIZ 1080p to 1440p, OUT HDR 10-BIT. Ảnh là một khung hình do FSR3 tạo ra, khung thứ hai trong hai khung theo sau một khung thật" width="88%"></p>
<p align="center"><sub>ON X3, Multiplier X3, UNLOCK FG 120HZ, FSR3 chạy cùng FSR4-SOLIZ 1080p → 1440p trên PS5 thường: 34.5 fps thật
+ 67.2 tạo thêm = 101.7 trên màn hình. Đây là một trong các khung hình tạo thêm, chụp từ xa, kèm thanh thông số như lúc hiển thị.</sub></p>

- **Chỉ Output 1440P.** ON X3 và ON X4 khóa Output ở 1440P suốt cả phiên chơi: FSR4 bỏ các cặp 4K của nó ra,
  và phần bộ nhớ đó dùng để chứa các khung hình tạo thêm. Dòng Output bị làm mờ ở 1440P và có ghi rõ điều này. **Output 4K
  chỉ có x2:** chọn Frame gen ON rồi khởi động lại game để chạy 4K có frame generation.
- **UNLOCK FG 120HZ chọn hệ số theo frame rate thực của game**, để màn hình nhận đủ 120: x2 khi trên 50 fps, x3
  khi dưới 46.1, và với ON X4 thì x4 khi dưới 33.3 (quay về x3 khi trên 35.3). Limiter đi theo (60 / 40 / 30 fps thật). Một
  lần hạ bậc mà game lập tức quay lại ngay (do GPU là giới hạn) sẽ chờ 15 s trước lần thử tiếp theo, thời gian chờ nhân đôi dần tới tối đa
  4 min. Với ON X4, khi limiter đang giữ game lại (x4 giữ game ở 30 fps) thì không đo được frame rate thực của game, nên
  việc hạ bậc từ đó là một lần thử sau khi đã ở hệ số đó 60 s; lần nào bị quay lại thì chờ 2 min, nhân đôi dần tới tối đa 16 min.
  **Dưới x4:** khi đến x4 cũng không giữ nổi 30 fps thật (khung hình thật bị trễ từ 1 % trở lên trong ~8 s), hệ số
  lùi về 30 thật + 1 tạo thêm, mỗi khung hình nằm trên màn hình 2 vblank (đều đặn 60), limiter vẫn ở 30. Lần thử quay lại
  x4 diễn ra khi mức 30 đã giữ được ở đó trong 60 s; lần thử nào lại hụt 30 trong vòng 20 s thì chờ 2 min, nhân đôi dần tới tối đa 16 min.
  X4 cố định (Multiplier) thì vẫn luôn là x4.
  Với ON X3 / ON X4, lựa chọn đầu tiên của dòng Mode là **40→120**: 40 thật + 2 tạo thêm, cố định.
- **Multiplier** (trang Main, áp dụng ngay): cách UNLOCK FG 120HZ xử lý hệ số, khi dùng Generator FSR3. **DYNAMIC (BETA)**
  chọn hệ số theo frame rate như trên (beta: đang được thử độ ổn định). **X2**, **X3** và **X4** giữ cố định hệ số: X3 là 40 fps thật + 2 tạo thêm, X4 là 30 thật + 3 tạo thêm, bất kể
  frame rate thực của game (game chạy chậm hơn mức đó thì hiển thị dưới 120). X3 cần Frame gen ON X3 hoặc ON X4, X4 cần ON X4;
  không có layout đó thì X4 chạy như x3, còn cả hai chạy như x2. Chọn X3 / X4 khi Frame gen đang ON sẽ tự chuyển dòng Frame gen sang
  ON X3 / ON X4 (layout đó sẽ có ở lần mở game sau). Khi dòng Generator ở MOTION (đã chọn,
  kể cả trước khi mở lại game), dòng này hiện X2 và bị làm mờ: MOTION chỉ có x2. Các khung hình tạo thêm không miễn phí với GPU (đo trên máy
  thường ở 1440p: khoảng 4.3 ms cho một khung của x2, 6.9 ms cho hai khung của x3, 10.1 ms cho ba khung của x4, tính trên mỗi khung hình thật; xem bảng
  bên dưới), nên X3 cố định có thể là lựa chọn nhanh hơn ở những chỗ DYNAMIC cứ tụt xuống x4.
**Đo trên PS5 thường với F7** (12 tháng 12 năm 2026; GTA VI 01.002.001, HDR, FSR4-SOLIZ LITE 1080p → 1440p,
UNLOCK FG 120HZ, Generator FSR3, Multiplier cố định; cùng một chỗ trong thế giới game, camera chờ (idle) của game trôi nhẹ, mỗi lần
270 s). Thời gian GPU là timestamp của chính payload: thời gian thực trôi qua trên một GPU mà game cũng đang dùng, nên sẽ tăng ở các
cảnh nặng hơn (x3 đo được 5.6 ms ở một chỗ yên ắng hơn).

| Multiplier | Fps thật | Trên màn hình | Frame generation FSR3, mỗi khung hình thật | Field + optical flow (một lần) | Mỗi khung hình tạo thêm | FSR4-SOLIZ LITE |
|---|---|---|---|---|---|---|
| X2 | 36.3 | 72.8 | 4.3 ms | 1.6 ms | 2.5 ms | 2.27 ms |
| X3 | 31.6 | 94.2 | 6.9 ms | 1.9 ms | 2.4 ms | 2.30 ms |
| X4 | 29.6 | 118.4 | 10.1 ms | 2.3 ms | 2.5 ms | 2.26 ms |

X2 giữ được nhiều khung hình thật nhất (game phản hồi tay cầm nhanh nhất); X4 lấp đầy màn 120 Hz một cách đều đặn (30 thật × 4) với
cái giá khoảng 10 ms thời gian GPU mỗi khung hình thật; X3 nằm giữa hai mức đó, số khung hình thật của nó chưa tới mức 40 mà limiter cho phép ở đây.
Bản thân FSR4 ở cùng chỗ đó, 1080p → 1440p: **FSR4-SOLIZ LITE 2.3 ms**, **FSR 4.1.2 4.2 ms** mỗi khung hình (150 s với X4).

- **Bộ nhớ:** các cặp 1440p của FSR4 chiếm 168 MiB và pool x3 chiếm 232 MiB; game còn giữ được ~148 MiB (đo thực tế). Pool x4
  là ~254 MiB (ba đầu ra, ba motion pyramid dùng chung tầng kích thước đầy đủ), nên game sẽ còn ~126 MiB
  (ước tính từ chính kích thước cấp phát của máy). Cả hai đều được kiểm tra lúc khởi chạy so với mức 80 MiB mà game buộc phải giữ.
- **Khi không đủ chỗ:** ON X4 lùi về x3, rồi về x2 (layout của Frame gen ON, dòng Output mở lại). Các dòng
  `F5: x4 asked` / `F5: x3 asked` trong log FSR4 cho biết thiếu bao nhiêu, và phần trợ giúp của dòng Frame gen cũng báo điều đó ngay trong
  game. Không có khung hình tạo thêm thứ ba của FSR3 thì layout x4 chạy x3.

| Công tắc trong `/data` | Tác dụng |
|---|---|
| `ps5-fg-f4-x3` / `ps5-fg-f4-x4` | ON X3 / ON X4 (menu tự ghi; bật cái này sẽ xóa cái kia), áp dụng ở lần mở game sau |
| `ps5-fg-x3cap` | áp dụng ngay: tối đa x3 trên layout x4, không cần mở lại game |
| `ps5-fg-f5-pin3` / `ps5-fg-f5-pin4` | áp dụng ngay: X3 / X4 của dòng Multiplier (X2 là `ps5-fg-f5-nodyn`) |
| `ps5-fg-f5-nodyn` / `ps5-fg-x2` | áp dụng ngay: x2 trong UNLOCK FG 120HZ, không đổi hệ số động (`ps5-fg-x2` còn đặt một khung hình tạo thêm ở 120 Hz khi bắt đầu phiên chơi) |
| `ps5-fg-f5-copyfirst-off` | áp dụng ngay: đưa cách present của layout x4 (copy trước các ảnh của một block vào các display buffer còn trống, rồi mới flip) về lại kiểu copy và flip từng ảnh một; `ps5-fg-f5-copyfirst` bật nó cho x3. Nếu thread copy không copy gì trong 2 s, copy first tự tắt trong phiên đó (`F5d: copy first OFF for this session` trong `ps5-worker.txt`) |

**Tình trạng:** x3 và x4 đều đã chạy trên PS5 thường: bảng ở trên đo bằng F7 ngày 12 tháng 12 năm 2026 (từ đó tới nay F7b chỉ làm
bước UI motion của FSR3 nhẹ hơn). Các dòng capture không chụp được block x4 (chúng chỉ chứa được tối đa bốn ảnh). Log worker
(`ps5-worker.txt`) có một dòng cho mỗi lần đổi hệ số động, ví dụ `F5c: dynamic: x3 -> x4 (...)`, và
`F5h: dynamic: x4 -> x2 at 30 (...)` cho trường hợp lùi xuống dưới x4.

**Sắp tới:**

- **Chế độ 30 → 120 cố định** cho ON X4 (30 thật + 3 tạo thêm), bên cạnh hệ số động trong UNLOCK FG 120HZ.

### Nên dùng kèm: OnionHEN Mod

Hãy chạy bản fork này cùng **[OnionHEN Mod](https://github.com/windystrife/onionhen-mod)**, bản mod OnionHEN của windystrife (GPL-3.0,
dựa trên upstream v1.0.0-beta3). Overlay trong game của nó (*Toolbox → Monitoring & Display → Overlay style*: Compact,
Detailed hoặc FPS only) đọc file trạng thái của payload này trong GTA VI và hiển thị **FG, UPSCALE, FRAME TOTAL / REAL / GEN,
OUTPUT, GPU TIME và PRIMS** bên cạnh DRAWS của chính nó, frame pacing (1 % / 0.1 % lows, P99, số lần giật), nhiệt độ, mức quạt (fan
duty) và công suất APU. Toolbox của nó cũng có ngưỡng nhiệt cho quạt (dòng **Tuning → Fan** của payload này làm việc tương tự; chỉ dùng
một trong hai). Tải bản mod từ
bản phát hành mới nhất trong repo, hoặc thêm nguồn payload manager của nó:
`https://raw.githubusercontent.com/windystrife/onionhen-mod/main/pldmgr/payloads.json`.

## Cách hoạt động

<p align="center"><img src="docs/readme/fsr4/how-it-works-fsr4.png" alt="Cách bản fork này hoạt động: game render 1080p ở 40 khung hình mỗi giây; FSR4-SOLIZ LITE (hoặc bản FSR 4.1.2 đầy đủ) upscale từng khung hình lên 1440p hoặc 4K thay cho TAA của game, sau đó game thêm phần hậu kỳ, HUD và menu của nó; frame generation FSR3 (x2, x3 hoặc x4, hoặc MOTION hoặc LSFG) dựng các khung hình xen giữa từ motion vector, depth và optical flow, giữ HUD từ khung hình thật; TV hiển thị 120 khung hình mỗi giây" width="100%"></p>

Payload hook vào hai chỗ trong game: lệnh gọi đưa từng khung hình ra màn hình, và lệnh gọi upscaler vốn đã nhận sẵn
**motion vector và depth** của khung hình. Trong bản fork này, **FSR4 chạy ngay tại lệnh gọi upscaler đó, thay cho
TAA của game**: nó nhận bản render độ phân giải thấp (ví dụ 1080p) cùng motion vector và depth, rồi xuất ra khung hình 1440p
hoặc 4K, sau đó game vẫn thêm phần hậu kỳ, HUD và menu của nó lên trên như bình thường. Mỗi khi game xong
một khung hình, frame generation chạy như một phần công việc GPU của chính game và dàn đều các khung hình thật lẫn khung hình tạo thêm ra ở
120 Hz (hoặc 60): mỗi khung hình thật có một khung tạo thêm ở x2, hai ở x3, ba ở x4.

**MOTION** dịch cả hai khung hình thật theo motion vector của game tới thời điểm ở giữa và dùng depth để xác định
vật nào ở phía trước. Phần nền mà một vật đang di chuyển để lộ ra được lấy từ chính khung hình thật có hiện phần nền đó. HUD,
menu và đường viền của nhân vật người chơi được giữ từ khung hình thật, nên chữ vẫn sắc nét và không có vệt nào kéo theo sau
nhân vật. **FSR3** làm cùng việc đó bằng optical flow của AMD, còn **LSFG** bằng optical flow của Lossless Scaling, không cần
motion vector nào.

## Menu trong game

<p align="center"><img src="docs/readme/menu-pages.png" alt="Bốn trang của menu trong game ở bản build FSR4 của fork này, được vẽ bằng chính code menu chạy trên máy (native/tools/readme_pictures.py): Main với Mode UNLOCK FG 120HZ, Frame gen ON, Multiplier X2, Generator FSR3; Tuning; Upscaling với FSR4-SOLIZ từ 1080p lên 1440p; Game patches" width="88%"></p>

Giữ **L1 + R1 rồi bấm touchpad** để mở menu, hoặc dùng các nút đã chọn ở **Tuning > Menu button** (xem bên dưới).
Lên / Xuống để chọn, Trái / Phải / nút Cross để thay đổi, nút Circle để quay lại. Mọi thay đổi đều được lưu ngay và giữ
cho lần mở game sau.

| Trang | Các dòng |
|---|---|
| **Main** | Preset (`AUTO` / `QUALITY` / `PERFORMANCE` / preset của bạn), Mode (`40 LOCK 120HZ`, `UNLOCK 120HZ` - `UNLOCK FG 120HZ` khi frame generation đang chạy -, `30 LOCK`, `UNLOCK 60HZ`, `OFF (30)`), Frame gen, Multiplier (`DYNAMIC (BETA)` / `X2` / `X3` / `X4`), Generator (`MOTION` / `FSR3` / `LSFG`, áp dụng ở lần mở game sau), Sharpness, Color & contrast |
| **Tuning** | HUD, UI masks, Scene changes, Character guard, Anti-Lag, Menu button, Fan, Save as preset (các dòng riêng của mỗi generator chỉ hiện khi generator đó đang được chọn), Look & world (mở trang LOOK & WORLD) |
| **Upscaling** | Upscaler (`OFF` / `GAME TAA` / `FSR4-SOLIZ` / `FSR4`), Output (1440p / 4K), Render resolution, Texture detail, Keep after restart, Graphics menu, Game graphics, Game TAA under FSR4, Capture comparison, Capture frame gen set |
| **Game patches** (bản vá game) | Launch resolution, Launch upscale, Overlay, Motion blur, Skip intro logos, Dynamic weather, Story Mode Weather Fix, Field of view, Auto-launch, VI-Patch & XML patches (trang của [VI-Patch](#vi-patch-trong-menu) trước, rồi đến bản vá của bạn) |

Một banner nhỏ ở góc trên bên phải sẽ báo khi frame generation bắt đầu chạy và khi một thay đổi độ phân giải được áp dụng.

**Fan** (Tuning, F5f, đã chạy trên máy thật): mức nhiệt mà quạt của máy bắt đầu tăng tốc - `AUTO` (đường cong mặc định của máy,
77 °C) hoặc 70 / 65 / 60 / 55 / 50 °C. Càng thấp thì càng mát và càng ồn. Menu ghi file `/data/ps5-fg-fan-<C>`;
auto-launcher (hoặc, nếu không có nó, thì payload trong lúc game chạy) ghi ngưỡng này vào `/dev/icc_fan` mỗi 2 s, giống cách phần điều khiển quạt của
[OnionHEN Mod](#nên-dùng-kèm-onionhen-mod) vẫn làm, và ghi mức 77 °C mặc định của máy một lần khi chuyển về lại
`AUTO`. Nếu không có file công tắc đó thì không ghi gì cả. Mỗi lúc chỉ dùng một bộ điều khiển quạt (đừng dùng cái này cùng lúc với của OnionHEN Mod).

**Menu button** (Tuning, nút mở menu): các nút dùng để mở và đóng menu, để đỡ bấm nhầm. `L1+R1+TOUCH` (giữ L1 + R1 rồi
bấm touchpad, mặc định), `HOLD 1 S` (giữ L1 + R1 + touchpad trong 1 giây), `L3+R3` (bấm cùng lúc hai cần analog) hoặc
`L3+R3 HOLD` (giữ cả hai cần analog trong 1 giây). Áp dụng ngay: lần mở menu kế tiếp dùng lựa chọn mới. Khi tất cả các
nút đã chọn đang được giữ, game không nhận gì từ tay cầm - với các giá trị HOLD là trong suốt 1 giây đó, và thả ra sớm
thì không mở gì - nên khi chọn L3 + R3 thì game không còn nhận L3 + R3 bấm cùng lúc nữa. Từng nút riêng lẻ vẫn tới được
game. Nút Circle vẫn đóng menu từ trang chính. Công tắc: `/data/ps5-fg-menukey-hold`, `/data/ps5-fg-menukey-l3r3`,
`/data/ps5-fg-menukey-l3r3-hold`; không có cái nào, hoặc có nhiều hơn một, là giá trị mặc định.

**Thanh thông số** (Game patches > Overlay > `STATS`): thanh theo dõi game của [OnionHEN Mod](#nên-dùng-kèm-onionhen-mod), giữ nguyên
màu và bố cục của nó: fps FRAME / REAL / GEN, nhiệt độ và mức dùng CPU, nhiệt độ, xung và tỉ lệ bận của GPU, mức quạt, độ phân giải
render, số draw và primitive mỗi khung hình, upscaler, công suất APU và định dạng đầu ra, nằm giữa phía trên. Tuning > Overlay
position đổi vị trí ngay: `TOP` (mặc định), `BOTTOM`, hoặc `AUTO` - xuống giữa phía dưới khi `config.ini` của OnionHEN Mod
đặt thanh riêng của nó ở trên. `/data/ps5-fg-statbar-old` đưa overlay nhỏ ở góc trên bên trái trở lại. Chỉ số hơi nóng
chuyển màu hổ phách, chỉ số quá nóng chuyển màu đỏ.

Tỉ lệ bận của GPU (`GPU 61°C 2230MHz 63%`, các bản build FSR4, F5f, chưa kiểm tra trên máy thật) được tính từ hai timestamp GPU
mà module vốn đã đặt vào mỗi khung hình và các mốc thời gian CPU quanh chúng: mỗi khung hình tính
`min(span, label seen - submit) + FG block` trên toàn bộ chu kỳ của nó, gộp trong một giây, nên thời gian GPU phải chờ
game (frame limiter, Anti-Lag, cảnh bị giới hạn bởi CPU) không bị tính vào. Với phần việc đồ họa của game này, con số chỉ có thể bị đọc cao lên, không bao giờ thấp đi;
các queue khác không được tính. Chưa có giá trị cho đến khi có đủ một giây khung hình mang timestamp.

### Trainer (thử nghiệm)

<p align="center"><img src="docs/readme/trainer-pages.png" alt="Năm trang của trainer, vẽ bằng chính code menu của máy (native/tools/readme_pictures.py) từ một trạng thái mẫu: TRAINER với các hàng PLAYER, WEAPONS, VEHICLE và WORLD, rồi bốn trang đó" width="88%"></p>

Chỉ trong chế độ cốt truyện, cho game bản 01.002.001. Bấm **Triangle** khi menu đang mở: trang TRAINER (Circle để quay
lại). Bốn hàng đầu mở các trang **PLAYER**, **WEAPONS**, **VEHICLE** và **WORLD** (Cross để mở, Circle để quay về);
bên dưới là **To map waypoint** và bốn **vị trí đã lưu** (Slot, Go to slot, Save here).

- **PLAYER**: God mode, Never wanted, Wanted level (0-5), Heal, Infinite stamina, Run speed (tối đa +15%, mức cao nhất
  game nhận), Invisible, Super jump (thử nghiệm).
- **WEAPONS**: Infinite ammo (băng đạn luôn đầy nên không phải nạp lại), Refill ammo và Weapon set (DEFAULT, MELEE hoặc
  FIST & KNIFE: các bộ vũ khí có tên sẵn của game).
- **VEHICLE**: Spawn (16 xe), Repair, Vehicle god mode, Flip upright.
- **WORLD**: Hour, Freeze time, Weather, Clear weather, Season, Slow motion, Traffic, Pedestrians.

Hour và Freeze time ghi thẳng vào đồng hồ của game và chạy được mà không cần gì thêm. Mọi thứ khác cần script tick, chỉ
được gắn vào khi có công tắc `/data/ps5-fg-trainer` (Cross ở hàng State tạo nó; có hiệu lực từ lần chạy sau). Không có
công tắc đó thì code của game không bị đụng tới. Hàng State ghi READY, CLOCK ONLY, NOT STORY hoặc OFF và lý do. Không
có gì chạy ngoài chế độ cốt truyện, và mọi công tắc trên các trang này đều OFF mỗi lần chạy: không có gì được nhớ trừ
lựa chọn thời tiết, mùa, vị trí và xe (các vị trí nằm trong `/data/ps5-fg-tr-slots.txt`, xe trong
`/data/ps5-fg-tr-vehicle`).

Cần biết: God mode không chặn được những cái chết có kịch bản. Never wanted và Vehicle god mode có thể làm kẹt một
nhiệm vụ cần cảnh sát hoặc cần xe bị phá: hãy tắt chúng cho nhiệm vụ đó. Refill ammo đổi số đạn, và save giữ số đó.
Spawn dùng chính cheat gọi xe của game, nên game có thể đánh dấu save là đã dùng cheat; khi đi bộ, xe mới thay xe trước,
còn khi đang lái thì xe trước được giữ lại. Weapon set **thay** toàn bộ vũ khí đang mang bằng bộ đó, và save giữ kết
quả này.
Super jump đẩy lên trên trong những khoảnh khắc đầu của cú nhảy và không làm gì với sát thương khi rơi: hãy dùng kèm
God mode. Đây là bản thử, và sẽ bị bỏ nếu trên máy thật nó không nhảy cao hơn rõ rệt. Không có giáp, không có tiền và
không có "cho tất cả vũ khí": bản game này không có cách an toàn để đặt chúng. Log:
`/data/ps5-framegen-logs/ps5-trainer.txt`. Hãy sao lưu save trước khi thử bất cứ thứ gì.
**Season** (GAME / FOG / RAIN / SUNNY / STORM; Left / Right để chọn, Cross để áp dụng) yêu cầu game chuyển sang chu kỳ
thời tiết của mùa đó, lấy từ [ViceTuner](https://github.com/HSgod/ViceTuner) (HSgod): thay đổi trong vài phút, không
chạy khi một nhiệm vụ hay script đang giữ thời tiết, và game có thể đặt lại mùa của nó; GAME dừng các lần thử của
chúng ta. Lựa chọn được giữ trong `/data/ps5-fg-tr-season`.
Các hàng mưa cho mưa đúng độ của từng hàng. Trên 01.002.001 mưa không đến từ giá trị mưa riêng của kiểu thời tiết:
mỗi khung hình, bước time cycle của game chọn modifier mưa (một chỉ số chung cho cả game, trên máy là 5) và cho nó một
lượng mưa lấy từ time cycle; mức mưa bằng lượng đó nhân một trọng số. Các kiểu DRIZZLE / RAIN / THUNDERSTORM cũ không
cho lượng nào, nên game bỏ modifier (-1) và không có mưa; am_hurricane thì có. Game có sẵn hai word cho việc này, chỉ
dùng khi thế giới bị đóng băng: lượng mưa ghi đè và chỉ số modifier ép (cả hai là -1 khi không dùng). Vì vậy
**DRIZZLE**, **RAIN**, **SHOWER** và **THUNDERSTORM** đặt đúng kiểu của mình và ghi hai word đó: chỉ số game tìm được cho
modifier mưa, và lượng mưa = giá trị mưa riêng của kiểu (DRIZZLE 0.40, RAIN 0.60, SHOWER 0.20, THUNDERSTORM 1.00).
Giá trị riêng của **THUNDER** là 0.00 nên nó dùng kiểu của THUNDERSTORM. **HURRICANE** giữ chỗ game đưa nó tới
(am_hurricane, tự có mưa). Hai word chỉ được ghi đè lên giá trị chưa dùng của game và khi thế giới không bị đóng băng;
chúng được trả lại khi Clear weather, khi chọn hàng Weather tiếp theo, khi nhiệm vụ hay script lấy thời tiết, và khi
trainer tắt. Nếu không ghi được, hàng đó chuyển sang am_hurricane_au / am_hurricane (mưa to). Nếu 10 s sau kiểu của
hàng vẫn khô, hàng được bấm lại trên kiểu hurricane đó với cùng lượng mưa. Log có các dòng `rain:` và `rain words`,
và 10 s, 60 s sau mỗi hàng là mức mưa, modifier và các giá trị time cycle.

Credits: GTA VI NativeDB from ScriptHook VI ([github.com/modpapi/scripthook-vi](https://github.com/modpapi/scripthook-vi)),
CC BY 4.0. Changed: reduced to the natives this mod calls. Native call forms and game-mode check after ScriptHook VI
(modpapi, GPL-3.0-or-later). Script tick point on PS5 after Chiev VI / ScriptHook VI PS5 (GPL-3.0-or-later).
Tên kiểu thời tiết và cách gọi được so với các menu khác (chỉ lấy thông tin, không lấy code): MandyMenu
([github.com/tsuremen2/MandyMenu](https://github.com/tsuremen2/MandyMenu), GPL-3.0), ViceHook
([github.com/0x000NULL/vicehook](https://github.com/0x000NULL/vicehook), MIT), basic-menu-src
([github.com/OnlyMoisties/basic-menu-src](https://github.com/OnlyMoisties/basic-menu-src)), GrandTheftMenu
([github.com/APOTHEKKER/GrandTheftMenu](https://github.com/APOTHEKKER/GrandTheftMenu)) và vice-mod-menu-ps5
([github.com/Kuroosh/vice-mod-menu-ps5](https://github.com/Kuroosh/vice-mod-menu-ps5)).

Ghi công cho các trang PLAYER, WEAPONS, VEHICLE và WORLD: tên, id và chữ ký native lấy từ cùng NativeDB đó (CC BY 4.0,
rút gọn còn các native mod này gọi). Chiev VI ([github.com/Lechefdev/chiev-vi](https://github.com/Lechefdev/chiev-vi))
và trainer của ScriptHook VI, GPL-3.0-or-later: cách gọi, nhịp giữ (hold), danh sách loại đạn, khóa model 64-bit và
ghi chú về tác dụng của từng native trong game; fork này là GPL-3.0, nên điều khoản của chúng được đáp ứng bằng cách giữ
các thông báo. Tên model xe: ragetools/vi-data (commit 83e3ab2), theo danh sách xe của ScriptHook VI. Dùng hàm cheat gọi
xe của game để spawn: trainer Z-ROX (GPL-3.0-or-later), qua ghi chú của Chiev VI; cách gọi nó từ thread đọc tay cầm trên
PS5 01.002.001: vice-mod-menu-ps5 ([github.com/Kuroosh/vice-mod-menu-ps5](https://github.com/Kuroosh/vice-mod-menu-ps5)),
chỉ lấy thông tin, không lấy code. Các địa chỉ PS5 trong mod này được đo trên bản game của chính chúng tôi.
Danh sách tính năng được so với Menyoo DX12 ([github.com/joeplenty/menyoo-dx12](https://github.com/joeplenty/menyoo-dx12)):
chỉ file MIT `docs/FEATURES.md`, không đọc hay dùng gì từ phần lõi của nó. Cũng được đọc để so sánh (MIT / Apache):
[github.com/nanoeray/ScriptHookVI](https://github.com/nanoeray/ScriptHookVI) và
[github.com/larpingvibecoder/gta-vi-scripthook](https://github.com/larpingvibecoder/gta-vi-scripthook).
ViceTuner (HSgod, GPL-3.0) đã được ghi công ở trên cho Season; các trang này không lấy thêm gì từ nó.

### Look & world (thử nghiệm)

Dòng cuối của Tuning, **Look & world**, mở trang LOOK & WORLD, port từ [ViceTuner](https://github.com/HSgod/ViceTuner)
v2.3.0 của HSgod (GPL-3.0). Game bản 01.002.001.

- **Look** (16 look của ViceTuner, giữ nguyên tên và giá trị: VICE CITY NEON, FILMIC CINEMA, NEO-NOIR B&W, ...),
  **Saturation**, **Exposure**, **Warmth**, **Bloom**, **Film grain** và **Lens effects** thay đổi các cài đặt màu của
  chính game (timecycle) mỗi khung hình, có hiệu lực ngay. Chọn một look sẽ đặt các dòng bên dưới theo look đó; sau
  đó mỗi dòng chỉnh riêng được. Color & contrast (Main) cộng dồn với look.
- Các dòng này cần look tick, chỉ được gắn vào lúc mở game khi có `/data/ps5-fg-look`. Trang này tạo công tắc đó khi
  có dòng nào khác giá trị gốc của game và xóa nó khi tất cả về giá trị gốc; các dòng được giữ trong
  `/data/ps5-fg-look.txt`. Không có công tắc thì code của game không bị đụng tới. Hàng State ghi READY, NEXT LAUNCH,
  OFF (code của game ở chỗ gắn tick khác dự kiến: không ghi gì) hoặc STOCK.
- **Quality lock** và **LOD lock** là bản vá game (mặc định tắt, áp dụng ở lần mở game sau): game thôi cắt chất lượng
  bóng đổ khi đang hành động, và thôi cắt tầm nhìn xa khi đi nhanh. Cả hai tốn thêm thời gian GPU; với LOD lock game
  có thể chậm lại 1-2 s khi lái xe.
- Log: các dòng `look:` trong `ps5-fg-loader.txt` và `ps5-worker.txt`.

Chạy ViceTuner cùng payload này không phải là cặp được hỗ trợ (cả hai cùng hook flip, tay cầm và việc đăng ký màn
hình): hãy tắt frame generation, 120 Hz, FOV và thời tiết của nó, hoặc chỉ dùng một trong hai.

<p align="center"><img src="docs/readme/stats-bar.png" alt="Thanh thông số, được vẽ bằng chính code của payload lên một khung hình game với các chỉ số mẫu: FRAME 49.5, REAL 34.6, GEN 14.9, CPU 66 °C 26 %, GPU 48 °C 2230 MHz, FAN 55 %, RENDER 1920x1080, DRAW 2572, PRIM 1.14M; hàng thứ hai UPS FSR4-SOLIZ 1080p to 1440p, APU 222 W, OUT SDR 8-BIT" width="100%"></p>

## Bắt đầu

**Bạn cần:**

- một máy PS5 hoặc PS5 Pro đã jailbreak, có ELF loader ở cổng 9021 (đang chạy kstuff);
- game ở phiên bản 01.002.001;
- nếu sau khi mở game mà không thấy log nào trong `/data/ps5-framegen-logs/`, nghĩa là với cấu hình của bạn game không truy cập được `/data`: hãy chạy
  ShadowMount+ trước;
- chỉ khi dùng LSFG: `Lossless.dll` của riêng bạn ([LSFG](#lsfg-lossless-scaling)).

**Cài đặt:**

1. Tải **[bản phát hành](https://github.com/Swordpdf/ps5-mvfg/releases/latest)** mới nhất. Ghi chú phát hành sẽ nói cần gửi file
   nào. Nếu muốn dùng FSR4-SOLIZ / FSR 4.1.2 với frame generation x3 / x4, hãy lấy `ps5-fg-f8.elf` (F8) từ
   **[các bản phát hành của fork này](https://github.com/windystrife/ps5-vicefx/releases)** thay vào đó.
2. Tắt game, rồi gửi file `.elf` tới cổng 9021. Nó sẽ chạy nền và bắt mọi lần mở game cho tới khi
   máy khởi động lại.
3. Mở game và load save của bạn. Frame generation bắt đầu chạy khi bạn đã vào thế giới game, và banner sẽ báo
   **FRAME GEN ON**.
4. Mở menu bằng **L1 + R1 + touchpad** (đổi được ở Tuning > Menu button). Bản cài mới sẽ bắt đầu với preset
   **AUTO**, preset này chọn 40 → 120 trên máy Pro dùng màn 120 Hz và 30 → 60 trong các trường hợp còn lại.

**Cập nhật:** gửi file mới thay cho file cũ. Cài đặt, preset và bản vá XML của bạn đều được giữ lại.

**PS5 Payload Manager:** thêm fork này làm nguồn (**Settings → Manage Sources → Add Source**) để cài bản phát hành mới
nhất ngay trên máy và nhận bản cập nhật ở đó:
`https://raw.githubusercontent.com/windystrife/ps5-vicefx/main/repo.json`. Nguồn này trỏ tới đúng file của bản phát
hành mới nhất, kèm SHA-256, nên trình quản lý kiểm tra mỗi lần tải. Chạy nó khi game đang tắt, như bước 2.

### LSFG (Lossless Scaling)

LSFG 3.1 là bộ tạo khung hình thứ ba chạy cùng FSR4. Nó làm việc chỉ từ hình ảnh (không cần motion vector), ở Output
1440p lẫn 4K. Lossless Scaling là app PC trả phí, nên không file nào của ViceFX kèm `Lossless.dll`: bạn tự mang bản của mình.

1. Trên PC, mở thư mục của Lossless Scaling (trong Steam: chuột phải Lossless Scaling → Manage → Browse local files),
   thường là `C:\Program Files (x86)\Steam\steamapps\common\Lossless Scaling\`, và lấy file `Lossless.dll` (đã thử với
   Lossless Scaling 3.2.2.0: 7.521.280 byte).
2. Chép nó qua FTP vào PS5 thành `/data/ps5-lsfg/Lossless.dll` (tạo thư mục `ps5-lsfg` nếu chưa có).
3. Trong menu, đặt **Generator** thành **LSFG**, rồi khởi động lại game: mỗi lần chơi chạy một bộ tạo khung hình, chọn
   lúc mở game.

Không có DLL thì phần trợ giúp của hàng Generator sẽ nhắc chép nó, và lượt chơi đó chỉ có khung thật.
`/data/ps5-fg-f4t-no4k` giữ LSFG ở Output 1440p; `/data/ps5-fg-f4t-off` bỏ LSFG khỏi hàng Generator.

## Máy và firmware

Firmware nào cũng chạy được: firmware chưa có dòng riêng trong `native/m2r/fw_profiles.h` sẽ dùng công thức chung, và log
của loader sẽ ghi là chưa được kiểm thử. Thứ quyết định máy có đủ chỗ hay không là bộ nhớ trống, chứ không phải firmware. Trên PS5 thường,
payload tự thu nhỏ khối bộ nhớ GPU của game đi 1 GiB để frame generation vừa chỗ.

| Máy | Đã có báo cáo chạy được |
|---|---|
| **PS5 Pro** | 11.60 · 13.00 · 13.40 · 13.60 |
| **PS5** (fat, slim) | 4.03 · 4.50 · 4.51 · 5.50 · 6.02 · 7.20 · 8.00 · 9.60 · 10.01 · 11.00 · 11.20 · 11.40 · 11.60 · 12.02 · 13.00 · 13.20 · 13.60 |

Máy test của chúng tôi là một PS5 Pro chạy 13.00. Các bản game đã được patch (backport, bật hoặc tắt PSSR) cũng chạy được: mọi chỗ
payload ghi vào đều được đối chiếu với byte gốc của game trước, và sẽ bỏ qua nếu không khớp.

## Cài đặt, preset và xử lý sự cố

- **Preset:** `AUTO`, `QUALITY` và `PERFORMANCE` có sẵn và được tính toán riêng cho máy và màn hình của bạn. Bạn có thể lưu preset
  của riêng mình từ trang Tuning, hoặc viết chúng thành file text trong `/data/ps5-fg-presets/`:
  ```
  name=Night drive
  mode=40-120          # 40-120 | 60-120 | 30-60 | unlocked | off
  generator=fsr3       # motion | fsr3 | lsfg
  sharpness=med        # off | low | med | high
  color=cinema         # off | subtle | vivid | cinema
  ```
- **Mọi cài đặt trong một file:** `/data/ps5-fg/settings.txt` liệt kê mọi công tắc, chia theo nhóm, kèm vài chữ mô tả cho từng cái.
  Bạn có thể sửa file này qua FTP nếu thích hơn là dùng menu.
- **Bản vá XML của riêng bạn:** các file XML PS Patch System trong `/data/ps5-fg-patches/` (và file riêng của PS Patch
  System) sẽ hiện ở trang **VI-Patch & XML patches** của menu, bên dưới dòng VI-Patch (file của VI-Patch có trang
  riêng: [VI-Patch trong menu](#vi-patch-trong-menu)). Mỗi mục hoặc được áp dụng trọn vẹn, hoặc không áp dụng gì, và không bao giờ ghi đè lên
  code của chính mod.
- **Khi PS Patch System đang chạy:** nó ghi các mục được bật trong cài đặt riêng của nó sau khi code frame
  generation đã được đưa vào phần code padding của game. Payload đọc các cài đặt đó
  (`/data/user/patches/xml_prospero/!_settings.xml`) và giữ code của mình tránh xa chúng. Khi chúng không chừa chỗ trống nào, payload
  không ghi gì ở lần mở game đó, nên game chạy không có frame generation, và log của loader sẽ nêu tên các mục cần
  tắt. Nếu vẫn có thứ gì ghi đè lên launch hook trước khi game dùng tới nó, hàm gốc của game sẽ được khôi phục
  và game khởi động không có frame generation thay vì bị crash (issue #2).
- **Cài đặt đồ họa của game:** Upscaling > **Graphics menu** `ON` (áp dụng ở lần mở game sau) thêm trang Graphics bị ẩn của chính game
  thành tab đầu tiên, `Graphics Settings`, trong menu Settings của game. Với `/data/ps5-fg-patch-gfxprobe` (lần mở game sau), payload ghi lại
  các cài đặt mà game đang chạy vào `/data/ps5-framegen-logs/ps5-gfxset.txt`, và mỗi thay đổi bạn làm ở đó đều có
  một bản ghi trước / sau: fps thật, thời gian GPU, số draw (`/data/ps5-fg-gfxset-shots`: chụp màn hình sau mỗi lần đổi). Nó chỉ
  đọc; hãy đứng yên khi đổi một dòng và chờ khoảng 10 s.
- **Game graphics (PS5 thường):** Upscaling > **Game graphics** `ON` (lần mở game sau) mở các trang riêng: một **Graphics
  preset** (`GAME`, `SERIES X`, `SERIES S`, `SERIES S LOW`: dùng giá trị của chính game cho các máy đó ở những chỗ mà giá trị
  của máy này cao hơn) và một giá trị cho từng cài đặt, lưu trong `/data/ps5-fg-game-graphics.txt` với cùng các key như
  `settings.ini` của kittygasm. Mỗi dòng chỉ có thể chỉnh nhẹ hơn so với giá trị gốc của game. `SERIES X` còn nâng hai dòng
  (tinted shadows, grass distance) sau khi đã có một lần mở game ghi nhận được lượng bộ nhớ trống, và tự ngừng nâng
  sau hai lần game kết thúc sớm liên tiếp hoặc khi thiếu bộ nhớ (`/data/ps5-fg-gfx-up-tripped.txt`; chọn lại `SERIES X`
  sẽ xóa trạng thái này).
  `/data/ps5-fg-patch-gamegfx-full` thêm danh sách đầy đủ: 99 cài đặt, có thêm các trang Textures, Post và nhiều trang khác.
- **Có gì đó không ổn?** Tắt game rồi gửi `/data/ps5-fg/report.zip` kèm thông tin máy, firmware và chế độ bạn dùng. File này chỉ chứa
  log của phiên chơi và cài đặt của bạn, không có gì khác.

## Các bản vá game có sẵn

| Bản vá | Tác dụng | Cảm ơn |
|---|---|---|
| Frame rate, xuất 120 Hz | Bước khung hình (frame step) của game cho 40, 60 hoặc không khóa, và xuất 120 Hz (dòng Mode) | illusionyy (lệnh gọi 120 Hz) |
| Tắt motion blur | Không còn blur làm nhòe những gì frame generation nội suy: tác động lên cả cài đặt lẫn cường độ của blur. Bật sẵn theo mặc định (Motion blur `ON` để bật lại blur) | leomars32012-cyber, Lilpez, ZiZc3 |
| Không vignette, không viền tối | Không còn góc tối khi chạy nhanh hay khi ngắm bắn, không bị tối ở mép màn hình: frame generation sẽ kéo méo phần tối đó theo thế giới game. Bật sẵn theo mặc định, không có dòng trong menu (`/data/ps5-fg-patch-novignette-off`, `-nodarkedges-off`) | ZiZc3, OverkillLabs3 |
| Không depth of field, không lens flare | Hậu cảnh sắc nét, không còn lens flare từ mặt trời và đèn, và lấy lại thời gian GPU trên PS5 thường. Bật sẵn theo mặc định, không có dòng trong menu (`/data/ps5-fg-patch-nodof-off`, `-nolensflare-off`; No Bloom của VI-Patch dùng chung dòng đầu của lens flare, cùng byte: cả hai đều được áp dụng) | ZiZc3 |
| Skip intro logos | Vào thẳng màn hình tiêu đề | ZiZc3 |
| Dynamic weather | Có lại mưa, mây và bão: thời tiết được chọn từ cả 181 chu kỳ của game (thử nghiệm) | HSgod, arctco |
| Story Mode Weather Fix | Mùa đi theo chương truyện (đông, xuân, hạ, thu) thay vì mùa đông suốt cả game; mỗi lúc chỉ dùng một bản vá thời tiết | ZiZc3, TaPiOn-, idarius |
| Field of view | Góc nhìn thứ ba hẹp hơn (70-90 %) hoặc rộng hơn 10-40 %; đổi ngay khi code đã vào (70-140 %); góc nhìn thứ nhất giữ nguyên như bản gốc | ZiZc3, Kemerd, HSgod (các giá trị hẹp) |
| Close game fix | Không còn bị treo (CE-108255-1) khi đóng game sau khi save; bật sẵn theo mặc định | Eizovoid |
| Lighter shadows | Bóng đổ và sương mù (volumetrics) đơn giản hơn: dành thời gian GPU cho frame generation. Tự bật trên PS5 thường, tắt trên Pro; không có dòng trong menu (`/data/ps5-fg-patch-lightgfx-off` để bỏ, `/data/ps5-fg-patch-lightgfx` để bật trên Pro); áp dụng ở lần mở game sau. Khi bản vá này bật, các dòng sun shadow và volumetrics trong Graphics menu sẽ không có tác dụng | Lilpez (LPZ Framegen), Roospi22 |
| Graphics menu | Trang Graphics bị ẩn của chính game thành tab đầu tiên, `Graphics Settings`, trong menu Settings của game: các cài đặt video, đồ họa nâng cao và đồ họa, kèm tên gọi. Mặc định tắt, thử nghiệm; áp dụng ở lần mở game sau | OverkillLabs3 (tên các cài đặt), ZiZc3 |
| Quality lock, LOD lock | Game thôi cắt chất lượng bóng đổ khi hành động / tầm nhìn xa khi đi nhanh (trang LOOK & WORLD). Mặc định tắt; áp dụng ở lần mở game sau | OverkillLabs3, HSgod |
| Bộ nhớ GPU -1 GiB | Dành chỗ cho frame generation trên PS5 thường, hoặc cho việc chạy cạnh PSSR trên Pro (tự động) | Lilpez (cách làm), artjsalina5 |
| PSSR ở 35 % | Cài đặt riêng của PSSR được tinh chỉnh cho frame generation trên Pro | bsk193 |

## VI-Patch trong menu

[VI-Patch](https://github.com/ZiZc3/VI-Patch) là một file XML PS Patch System gồm các bản vá GTA VI của ZiZc3 và những
người đóng góp. Menu chạy chính file của VI-Patch, trên một trang riêng; mod này không kèm theo bất cứ phần nào của
VI-Patch.

- **Lấy file:** `PPSA38500.xml` của VI-Patch từ [github.com/ZiZc3/VI-Patch](https://github.com/ZiZc3/VI-Patch) (bản
  release hoặc thư mục `src/`). Đặt nó ở `/data/ps5-fg-patches/VI-Patch.xml` (qua FTP), mở game, rồi vào Game patches >
  **VI-Patch & XML patches** > **VI-Patch**.
- **Lựa chọn áp dụng ở lần mở game sau**, và vẫn giữ nguyên khi bạn thay file bằng bản VI-Patch mới hơn. Một lựa chọn
  vừa đổi được chạy thử một lần trước: nếu game không vào được thế giới với nó, lần mở sau sẽ bỏ nó ra (`Held`) và áp
  dụng phần còn lại.
- Trang gồm: **Camera & controls**, **Characters**, **Gore** và **Picture** (bảng dưới), **Built in (11)**, **New in
  this file** (chỉ hiện khi file có mục mà menu chưa biết: các dòng `OFF` / `ON` đơn giản), **Untested entries**
  (`HIDE` / `SHOW`) và **Code room** (`FITS` / `NO ROOM`).

| Nhóm | Dòng | Giá trị | Tác dụng, nút bấm trong game |
|---|---|---|---|
| Camera & controls | First person | `OFF` / `ON` | R3 + D-pad Phải chuyển giữa góc nhìn thứ nhất và thứ ba |
| | Freecam | `OFF` / `ON` | R3 + D-pad Trái; sau đó cần analog để di chuyển và nhìn, R1 / L1 lên / xuống, R2 / L2 nhanh / chậm hơn, D-pad Lên / Xuống chỉnh tốc độ |
| | Gyro aim | `OFF` / `ON` | Giữ L2 và xoay tay cầm để ngắm |
| | No camera shake | `OFF` / `ON` | Không rung máy quay khi bắn, nổ và chạy nhanh |
| Characters | Play as | `LUCIA` / `MANDY` / `VICKY` | Mandy hoặc Vicky thay chỗ Lucia (đổi model) |
| | No clothing | `OFF` / `ON` | Giữ D-pad Xuống rồi bấm R3 |
| | Uncensored | `OFF` / `ON` | Bản AU / NZ: game không bị cắt. Chỉ trong story mode |
| | No criminal profile | `OFF` / `ON` | Phạm tội không còn làm giảm hồ sơ tội phạm của bạn |
| Gore | Gore dead bodies | `OFF` / `ON` | Xác chết vẫn có thể bị đứt chi |
| | Dismemberment | `OFF` / `25%` / `50%` / `100%` | Xác suất một phát bắn làm đứt chi |
| | Blast dismemberment | `OFF` / `ON` | Vụ nổ làm văng chi |
| Picture | Ultrawide | `OFF` / `21:9` / `32:9` | Cho màn hình ultrawide đặt ở chế độ kéo giãn 16:9 |
| | No Bloom | `OFF` / `ON` | Không còn quầng sáng quanh đèn, mặt trời và bầu trời |

Các nút này không có tác dụng khi menu frame generation (L1 + R1 + touchpad) đang mở: lúc đó game chỉ đọc được một tay
cầm không có nút nào được bấm. Không nút nào trong số đó trùng với phím tắt của menu.

**Không có trong menu:**

- Các mục frame rate và độ phân giải của VI-Patch (Unlock FPS, 60 FPS, 40 FPS, 1080p, 720p) bị bỏ ra khỏi menu: dòng
  Mode và trang Upscaling đã đặt những thứ đó.
- 11 mục đã có sẵn trong mod này; **Built in (11)** liệt kê chúng kèm dòng cần dùng: No Motion Blur (Game patches >
  Motion blur), Skip intro logos (Game patches > Skip intro logos), Weather fix (Game patches > Story Mode Weather Fix),
  Weather fix Classic (Game patches > Dynamic weather), hai preset PS5 Pro (mod tự đặt trên Pro: Upscaling > Pro mode),
  cùng No Vignette, No Dark Edges, No depth of field, No lens flare và Close game fix (bật sẵn theo mặc định).

**Giới hạn:**

- **Code room:** First person, Freecam, Gyro aim, No clothing, Play as, Dismemberment, No criminal profile, Ultrawide
  và No Bloom thêm code vào vùng đệm code của game, nơi code của frame generation cũng nằm. Mỗi mục đứng một mình đều
  vừa; các cặp sau chưa vừa: No clothing với Play as, Freecam, Gyro aim, Dismemberment hoặc No criminal profile; Play as
  với Freecam hoặc Gyro aim; Ultrawide với Freecam; Freecam với Gyro aim. Story Mode Weather Fix, Field of view và bộ đếm
  FPS cũng chiếm chỗ ở đó: khi bật Story Mode Weather Fix, No clothing và Play as không vừa ngay cả khi đứng một mình.
  Menu từ chối lựa chọn không vừa và nêu tên mục cần tắt; lúc mở game, mục không còn chỗ sẽ bị bỏ qua, nên frame
  generation luôn khởi động được.
- **Freecam và Gyro aim** dùng những ô nhớ mà các cài đặt Game graphics / Series S cũng dùng: khi một trong hai đang
  bật, các cài đặt đó bị bỏ qua ở lần mở game ấy (dòng tương ứng có ghi rõ).
- **Mục chưa thử nghiệm:** các mục thêm code chưa được thử cùng frame generation. Chúng hiện `UNTESTED` và không được
  áp dụng cho đến khi **Untested entries** của trang là `SHOW` (`/data/ps5-fg-vp-untested`).

**Đừng:**

- Bật cùng các mục đó trong PS Patch System nữa: chỉ chọn các mục của VI-Patch trong menu này.
- Nạp payload riêng của VI-Patch (`vipatch.elf`) cùng với frame generation. Theo bản đồ cave của chính VI-Patch, các
  tính năng chỉ có trong payload của nó dùng 0x8f69380.. và 0x8f69400.. trong vùng đệm code, cùng 0xe7c5500,
  0xe7c6000.. và 0xe7c7020.. trong trang dữ liệu, đúng chỗ frame generation giữ các đầu vào công bố, `reg_shared` và
  `alloc_shared`. Những tính năng chỉ có trong payload đó (radio tùy chỉnh, cài đặt ẩn, 120 Hz, bộ lọc màu) không có
  trong file XML và không dùng được ở đây.

VI-Patch của ZiZc3 và những người đóng góp: Criminal, HSgod, OverkillLabs3, Eizovoid, TaPiOn-, idarius, Kemerd
(VIctory), SoftCastleCode (Freecam), Raul. Bản vá của họ, file của họ; mod này chỉ chạy nó.

## Tự build

Xem **[BUILD.md](BUILD.md)**. Tóm tắt: một shell Linux hoặc WSL (macOS cũng được), PS5 payload SDK kèm toolchain
LLVM của nó, và các header Vulkan. Bản build FSR4 (`toolchain/fsr4/build-f1-wsl.sh`) không đưa `Lossless.dll` vào
payload: LSFG đọc shader từ bản của riêng người chơi trong `/data/ps5-lsfg/` lúc chạy (`G6_FSR4_LSFG=1`, bản phát hành).

| Thư mục | Bên trong có gì |
|---|---|
| `native/one/` | payload một file: khởi chạy, bản vá game, cài đặt |
| `native/auto/` | auto-launcher chạy thường trú và kích hoạt ở mỗi lần mở game |
| `native/m3b3/` | module trong game: frame generation (`mvfg.comp`), FSR3, LSFG, menu |
| `native/m2r/`, `native/m3b2/` | injector lúc khởi chạy, các dòng firmware, và phần dùng chung của loader |
| `driver/` | driver Vulkan PS5 mà module link tới (GPL-3.0, Mihawk-99) |
| `third_party/lsfg-vk/` | backend frame generation của Lossless Scaling (GPL-3.0, lsfg-vk + Eden Emulator Project) |
| `patches/` | các bản vá game dưới dạng file XML PS Patch System, và script đưa chúng vào build |

**Cách hoạt động chi tiết**, những gì gắn với game và firmware, và mọi công tắc nằm sau menu:
**[docs/technical.md](docs/technical.md)**. FSR3: [docs/fsr3.md](docs/fsr3.md).

Không kèm theo: `Lossless.dll` (app trả phí: không bản phát hành nào của fork này chứa nó), các bản build, ảnh chụp
khung hình.

## Người đóng góp

Dự án này được xây dựng từ công sức của những người đóng góp. Xin cảm ơn:

- **[@bsk193](https://github.com/bsk193)**: hỗ trợ 11.60, các profile theo từng firmware, bản vá "PSSR off" và
  công cụ dò firmware (#4); bản sửa nhịp khung hình (pacing) cho Pro 11.60 (#92); PSSR ở 35 % cùng frame generation (#164); chế độ TAA của Pro
  với L3 + R3 sạch, banner trạng thái, `settings.txt` và `report.zip` (#188).
- **[@hadobedo](https://github.com/hadobedo)**: một ELF cho mọi máy và dòng Auto-launch (#124), các chế độ frame rate
  áp dụng ngay (#167, #168), bản sửa tần số quét (#166), cơ chế loại bỏ (veto) định dạng HDR (#42), priming FSR3 (#158),
  Keep after restart, chỉ làm nét một lần khi HDR (#185), Mode OFF không cần copy (#186), không có I/O `/data` trên worker
  (#93), và chứng minh rằng xuất HDR dạng packed mới là đúng.
- **[@arctco](https://github.com/arctco)**: frame generation AMD FidelityFX FSR 3.1 có bảo vệ HUD và
  pass làm nét và màu an toàn cho HUD (#128); UI mask chính xác, bản sửa lỗi head của LSFG, phương án dự phòng optical-flow và các bản sửa HUD
  khi HDR (#153); Anti-Lag và bản sửa 181 chu kỳ thời tiết (#178); cải thiện chất lượng FSR3 và bản chạy lại (replay) shader của nó trên PC (#182).
- **[@ljk1291](https://github.com/ljk1291)**: LSFG với buffer 10-bit (HDR) (#29); độ phân giải render đổi trực tiếp và
  xuất 4K (#157); bản sửa heat-haze sau khi đổi trực tiếp (#194) và độ chi tiết texture đi theo độ phân giải render (#195).
- **[@VibePorter](https://github.com/VibePorter)**: UI mask chính xác lấy từ chính lớp UI của game (#138) và UI motion
  cho các lời nhắc và điểm đánh dấu (#163).
- **[@emoose](https://github.com/emoose)**: payload tự đặt tên cho chính nó (#110); vật thể mảnh ở phía trước bầu trời
  (#107); hình nhân vật bị nhân đôi khi xoay camera (#123); UI mask sau khi đổi độ phân giải (#183).
- **[@idarius](https://github.com/idarius)**: dòng 13.60 Pro (#21) và các phiên test của nó, frame generation khi
  vẫn bật PSSR (#36), tối ưu shader của MOTION (#141), và phần việc cho 13.60 bản stock (#196).
- **[@dr00tb](https://github.com/dr00tb)**: xuất HDR (#8), toolchain build tái lập được (#9), chẩn đoán lúc khởi chạy
  (#10), nhãn probe (#11), kiểm tra scrub (#12), và nghiên cứu PSSR-check (#7).
- **[@thenayr](https://github.com/thenayr)**: theo dõi display buffer của game qua các lần đăng ký lại (#25),
  khung HUD chỉ khi minimap hoặc la bàn đang hiện trên màn hình (#27), và 13.60 với game bản stock (#26).
- **[@holdmysocks](https://github.com/holdmysocks)**: hook PSSR lúc runtime + upscaler dự phòng (#73), và các
  quy tắc che khuất (occlusion) và cạnh cho motion vector (#75).
- **[@dilalej](https://github.com/dilalej)**: host test và CI (#55, #57-#61), build shader tách biệt (#54),
  form báo cáo test (#52), và việc auto-launcher đánh giá đúng một phiên OFF (#71).
- **[@illusionyy](https://github.com/illusionyy)** ([PS Patch System](https://github.com/illusionyy/ps-patch-system)):
  lệnh gọi xuất 120 Hz mà dòng Mode sử dụng, và việc ghi vào game từng trang bộ nhớ một trên 13.60 (#196).
- **[@matteobakalli](https://github.com/matteobakalli)**: dòng 12.02 cho PS5 thường và các bản sửa build trên macOS (#187).
- **[@syedshaazam6-dev](https://github.com/syedshaazam6-dev)**: tránh các dòng padding của PS Patch System
  (#161).
- **[@XarquiZ](https://github.com/XarquiZ)**: toolchain macOS (#51), và phần việc chỉ-MOTION cho PS5 thường / 13.60 cùng
  patcher đời đầu (#24).
- **[@artjsalina5](https://github.com/artjsalina5)**: kết quả và tài liệu cho PS5 thường 11.40 (#6), dòng PS5 thường,
  bộ nhớ GPU -1 GiB và bộ đếm FPS tích hợp (từ #15).
- **[@newHeath](https://github.com/newHeath)**: tinh chỉnh disocclusion và bóng đổ, near plane và kích thước render đổi trực tiếp,
  và hàm copy cho Zen 2 (#22).
- **[@unsuns06](https://github.com/unsuns06)**: PS5 thường trên 5.50 và việc khớp vblank (#100).
- **[@iliyanpetevpetrov](https://github.com/iliyanpetevpetrov)**: firmware 13.40 và việc chờ kết quả của hook
  (#130).
- **[@JMUtechnologies](https://github.com/JMUtechnologies)** (4.50, #53), **[@Alez36](https://github.com/Alez36)**
  (báo cáo PS5 thường 13.60, #56), **[@Dreh42](https://github.com/Dreh42)** (các phát hiện về bộ nhớ trên PS5 thường 13.60, #5),
  **[@emrankha97](https://github.com/emrankha97)** (13.60 Pro với PSSR, #33) và
  **[@Aznracer](https://github.com/Aznracer)** (tinh chỉnh 13.60 Pro và HDR packed trên 13.60, #34; FSR3: phụ đề được giữ nguyên trên nền đường bị warp, `still_ui`, #145).
- **[@Lilpez](https://github.com/Lilpez)** ([LPZ Framegen](https://github.com/Lilpez/LPZ-Framegen), GPL-3.0): bản vá
  tắt motion blur như cách áp dụng ở đó, các vị trí vá của "Lighter shadows" (GFX_FIX của nó), việc cắt bộ nhớ GPU lúc khởi chạy cùng kết quả trên PS5 thường 13.60, phương pháp
  Guard đứng sau character guard, và những ý tưởng mà dự án này đã áp dụng (launcher, dự phòng khi crash, menu trong game).
- **[@ZiZc3](https://github.com/ZiZc3)** ([VI-Patch](https://github.com/ZiZc3/VI-Patch), GPL-3.0): bản vá "Skip intro
  logos", code "Field of view" (view cave của VI-Patch) và "Story Mode Weather Fix" (Weather
  fix 3.3 của VI-Patch cùng các phát hiện về chương truyện của TaPiOn- và idarius), "No Vignette", "No Motion Blur" (cường độ blur), "No
  depth of field" và "No lens flare", phần byte của chúng đúng như VI-Patch công bố (port từ Swordpdf/ps5-mvfg TEST 5X,
  4b66bf7 / 50e9470).
- VI-Patch của ZiZc3 và những người đóng góp: Criminal, HSgod, OverkillLabs3, Eizovoid, TaPiOn-, idarius, Kemerd
  (VIctory), SoftCastleCode (Freecam), Raul. Bản vá của họ, file của họ; mod này chỉ chạy nó
  ([VI-Patch trong menu](#vi-patch-trong-menu)).
- **[@Roospi22](https://github.com/Roospi22)**: bản vá game "Lighter shadows and volumetrics" (ps5-mvfg #170, lấy từ
  GFX_FIX của LPZ Framegen).
- **OverkillLabs3** (issue 20 trong unlocker của HSgod): tên, offset và giá trị mặc định của 108 cài đặt đồ họa của game
  và các cài đặt video của nó, là nguồn đặt tên cho các dòng "Graphics menu" và log cài đặt. Bản thân Graphics
  menu là của ps5-mvfg (Swordpdf/ps5-mvfg, TEST 5V), được port sang đây; "Unlock hidden settings" của VI-Patch đã chỉ ra
  hàm nào cung cấp chữ cho game và các tab Settings được thêm vào ở đâu (không kèm code). Ngoài ra còn có nghiên cứu và
  bản vá đứng sau "No dark edges", đúng như VI-Patch công bố, và phần nghiên cứu đứng sau "Quality lock" và "LOD lock"
  (issue 20 của bản unlocker của HSgod).
- **[@Kemerd](https://github.com/Kemerd)** ([Broadside-RT](https://github.com/Kemerd/Broadside-RT), GPL-3.0): bộ lọc
  projection và quy tắc mở rộng góc nhìn mà code "Field of view" dựa trên.
- **[@HSgod](https://github.com/HSgod)** ([ViceTuner](https://github.com/HSgod/ViceTuner), GPL-3.0): các vị trí patch
  "Dynamic weather" (weather fix và bản sửa 181 chu kỳ); trang Look & world - vị trí hook timecycle, bảng ghi đè, 16
  look cùng tên, giá trị và quy tắc thanh trượt (port từ `vt_timecycle.c`), bảng patch Quality lock và LOD lock
  (`vt_antidowngrade.c`), các chu kỳ mùa của dòng Season trong Trainer (`heap_patch.c`), các giá trị Field of view hẹp,
  và cách đọc model máy cho log của loader.
- **[@tsuremen2](https://github.com/tsuremen2)** ([MandyMenu](https://github.com/tsuremen2/MandyMenu), GPL-3.0) và
  **[@0x000NULL](https://github.com/0x000NULL)** ([ViceHook](https://github.com/0x000NULL/vicehook), MIT, Copyright (c)
  2026 Ethan Aldrich): các tên thời tiết am_* mà hàng thời tiết của họ dùng (am_rain, am_heavyrain, am_thunder_storm,
  am_tropical_storm, am_hurricane, ...), được các hàng mưa của Trainer thử; SET_RAIN của ViceHook, nhờ đó thấy rằng trên
  PS5 native này ghi vào một word mà game không bao giờ đọc (không kèm code).
- **[@OnlyMoisties](https://github.com/OnlyMoisties)** ([basic-menu-src](https://github.com/OnlyMoisties/basic-menu-src)),
  **[@APOTHEKKER](https://github.com/APOTHEKKER)** ([GrandTheftMenu](https://github.com/APOTHEKKER/GrandTheftMenu)) và
  **[@Kuroosh](https://github.com/Kuroosh)** ([vice-mod-menu-ps5](https://github.com/Kuroosh/vice-mod-menu-ps5)): cách họ
  đặt thời tiết trên PS5 (theo chỉ số kiểu trên cả 168 kiểu, danh sách thời tiết, cheat đổi thời tiết của chính game và
  word mức mưa), và địa chỉ PS5 của handler SET_RAIN; chỉ lấy thông tin, không kèm code.
- **[@Eizovoid](https://github.com/Eizovoid)**: bản vá "Close game fix".
- **[@leomars32012-cyber](https://github.com/leomars32012-cyber)**: các vị trí vá game cho motion blur (không kèm
  code).
- **[@X1NONs](https://github.com/X1NONs)** ([PrefBar](https://github.com/X1NONs/PrefBar), GPL-3.0): cách overlay
  thông số đọc cảm biến của máy (không kèm code).
- **[OnionHEN Mod](https://github.com/windystrife/onionhen-mod)** (GPL-3.0): các trường của thanh thông số, màu theo nhóm,
  định dạng giá trị và cách xếp hàng, port từ thanh theo dõi game của nó.
- **Tombons** (Discord): các phát hiện về L3 + R3 trên PS5 thường, là cơ sở cho bản sửa tự động ở đó.
- Mọi người đang test trong Discord: log và ảnh chụp của các bạn đã giúp mỗi bản phát hành tốt hơn.

## Ủng hộ bản fork này

Các network FSR4 được train và test trên máy tính và máy PS5 riêng của windystrife. Nếu chúng giúp ích cho bạn, bạn có thể
[mời mình một ly cà phê qua PayPal](https://www.paypal.com/cgi-bin/webscr?cmd=_xclick&business=tungnt.rec%40gmail.com&item_name=Coffee%20for%20ViceFX&currency_code=USD) (**tungnt.rec@gmail.com**; bạn tự nhập số tiền trên trang PayPal). Cảm ơn bạn!

## Giấy phép

**GPL-3.0-or-later** (xem [LICENSE](LICENSE)). Payload có link tới driver Vulkan PS5 GPL-3.0 trong `driver/`
(Copyright (C) 2026 Mihawk-99), nên toàn bộ tác phẩm là GPL-3.0. Font chữ của menu: DejaVu Sans
([giấy phép](third_party/dejavu-fonts/LICENSE)). Trainer: GTA VI NativeDB from ScriptHook VI
(github.com/modpapi/scripthook-vi), CC BY 4.0. Changed: reduced to the natives this mod calls. Native call forms and
game-mode check after ScriptHook VI (modpapi, GPL-3.0-or-later). Script tick point on PS5 after Chiev VI / ScriptHook VI
PS5 (GPL-3.0-or-later).
