# Hướng dẫn Cài đặt & Sử dụng Belacoder với Adaptive Resolution & SRT QoS

Tài liệu tổng hợp danh sách các gói phần mềm (Packages) đã cài đặt và hướng dẫn vận hành toàn bộ hệ thống Live Video Encoder với Belacoder, GStreamer, SRT và Adaptive Bitrate / Resolution.

---

## 1. Danh sách các gói phụ thuộc (Dependencies & Packages)

### 1.1. Công cụ biên dịch & Quản lý thư viện
* `build-essential` (gcc, g++, make, libc-dev)
* `pkg-config`
* `cmake`
* `git`
* `libssl-dev`

### 1.2. Thư viện & Plugins GStreamer 1.0
* `libgstreamer1.0-dev` (Header C GStreamer Core)
* `libgstreamer-plugins-base1.0-dev` (Header GStreamer AppSink/AppSrc)
* `gstreamer1.0-plugins-base`
* `gstreamer1.0-plugins-good` (v4l2src, jpegdec, mpegtsmux, ...)
* `gstreamer1.0-plugins-bad`
* `gstreamer1.0-plugins-ugly` (x264enc)
* `gstreamer1.0-libav` (avdec_h264, avenc_aac)
* `gstreamer1.0-tools` (gst-launch-1.0, gst-inspect-1.0)
* `gstreamer1.0-alsa` (alsasrc)
* `gstreamer1.0-x` (autovideosink / ximagesink)

### 1.3. Thư viện SRT (Secure Reliable Transport)
* `libsrt-openssl-dev` (hoặc `libsrt-dev` / hoặc build từ nguồn https://github.com/BELABOX/srt.git)

### 1.4. Công cụ kiểm thử mạng, Player & Tiện ích
* `ffmpeg` (ffplay)
* `iproute2` (Lệnh `sudo tc` quản lý NetEm mô phỏng băng thông & độ trễ)
* `v4l-utils` (`v4l2-ctl` kiểm tra camera)
* `alsa-utils` (`arecord` kiểm tra microphone)

---

## 2. Lệnh Cài Đặt Tất Cả Các Gói Trong 1 Bước

```bash
sudo apt update
sudo apt install -y \
    build-essential git cmake pkg-config libssl-dev \
    libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev \
    gstreamer1.0-plugins-base gstreamer1.0-plugins-good \
    gstreamer1.0-plugins-bad gstreamer1.0-plugins-ugly \
    gstreamer1.0-libav gstreamer1.0-tools gstreamer1.0-alsa gstreamer1.0-x \
    libsrt-openssl-dev ffmpeg iproute2 v4l-utils alsa-utils
```

*(Nếu bản OS chưa có `libsrt-openssl-dev`, tự biên dịch SRT từ nguồn:)*
```bash
git clone https://github.com/BELABOX/srt.git
cd srt
./configure --prefix=/usr/local
make -j$(nproc)
sudo make install
sudo ldconfig
```

---

## 3. Biên Dịch Dự Án Belacoder

```bash
cd /home/viet/dangviet.xbstation/belacoder
make
gcc -O2 srt_receiver_qos.c -o srt_receiver_qos $(pkg-config srt --cflags --libs)
```

---

## 4. Các Tính Năng Đã Tối Ưu & Nâng Cấp

1. **Adaptive Resolution Scaling (720p $\leftrightarrow$ 480p $\leftrightarrow$ 360p $\leftrightarrow$ 240p):**
   - Tự động hạ độ phân giải khi mạng yếu / nghẽn.
   - Khi mạng mạnh lại: Kích hoạt **Fast Recovery** tăng tốc leo lại `720p` chỉ trong `1.5 - 2 giây`.
2. **Log thông tin đổi độ phân giải màu xanh lá cây (`\033[1;32m`):**
   - Hiển thị trực tiếp trên Terminal với chi tiết: Độ phân giải, Bitrate, RTT và Băng thông đo được.
3. **Công cụ giám sát chất lượng mạng SRT QoS (`srt_receiver_qos`):**
   - Đo RTT, Băng thông ước tính, Tỷ lệ mất gói (Loss Rate), Số gói bị drop trễ và gợi ý Latency tối ưu.
4. **Script khởi chạy 1 lệnh (`run_stream.sh`):**
   - Đặt tại `dangviet.xbstation/codegen/run_stream.sh`.
   - Tự động bật đồng thời SRT Receiver + ffplay và Belacoder Sender trong 1 Terminal duy nhất.
5. **Script kiểm thử mạng chuẩn Belacoder (`belacoder_network_test.sh`):**
   - Đặt tại `dangviet.xbstation/codegen/belacoder_network_test.sh`.
   - Giả lập 5 giai đoạn mạng từ siêu mạnh $\rightarrow$ 4G yếu $\rightarrow$ Nghẽn nặng $\rightarrow$ 3G yếu $\rightarrow$ Phục hồi.

---

## 5. Hướng Dẫn Vận Hành

### Chạy hệ thống phát & nhận stream:
```bash
/home/viet/dangviet.xbstation/codegen/run_stream.sh 5000 800
```

### Chạy giả lập mạng biến thiên để kiểm tra:
```bash
sudo /home/viet/dangviet.xbstation/codegen/belacoder_network_test.sh
```
