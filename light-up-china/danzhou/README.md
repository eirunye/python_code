# 点亮中国 · 海南儋州

从一枝爬上路灯的三角梅，到穿过玄武岩海蚀拱门的一束落日。全片 22.32 秒，1080 × 1920，25 fps，H.264 / AAC 双声道。

## 如何复现

GitHub 分支收录制作与验证代码。交付的工程压缩包还包含 assets 目录，里面有本片的八幅 AI 场景图、原创器乐、鼓击和海浪录音素材（音频均由 Sound 生成）。画面为艺术化重现，建筑、地貌和光线细节与现场可能有差异。

在 Linux 环境安装 Python 3.10 或以上版本、支持 OpenMP 的 g++、含 libx264 的 FFmpeg 和 Noto CJK 字体。进入本目录后运行以下命令。

```bash
python3 -m pip install -r requirements.txt
python3 build.py
python3 verify.py
```

字幕默认读取 /usr/share/fonts/opentype/noto 下的 NotoSerifCJK-Regular.ttc 和 NotoSerifCJK-Bold.ttc。其他安装位置可用环境变量 CJK_FONTS 指定。输出文件为 Danzhou.mp4。重复运行会覆盖同名输出。

## 剪辑表

| 画面 | 触发时间 | 位置 |
| --- | --- | --- |
| 1.png | 0.76 s | 那大镇文化北路 · 梅坚强 |
| 2.png | 4.04 s | 东坡书院 · 载酒亭 |
| 3.png | 6.32 s | 松涛水库 |
| 4.png | 8.48 s | 白马井渔港 |
| 5.png | 10.80 s | 洋浦千年古盐田 |
| 6.png | 13.04 s | 洋浦大桥 |
| 7.png | 15.36 s | 海花岛 · 国际会议中心 |
| 8.png | 17.52 s | 峨蔓 · 龙门激浪 |

## 修改与验收

- build.py 管理时间线、片名、印章、混音和编码。HITS 使用原始配乐中的音符起点，扣除开头裁切量后取整到视频帧。鼓声的起音和点亮效果使用同一帧号。
- expose.cpp 负责逐帧渲染。shots 提供每幅画面的起光坐标、相机推进量、横移、升降和水面位置。光传播的局部速度受亮度、色彩和纹理影响。
- verify.py 解码完整视频，检查规格与时长，测量每次起光前后亮度和色彩变化，并用互相关估计成片中鼓击相对视频帧的延迟。
- 替换素材时使用 assets/1.png 到 assets/8.png 竖幅图。三个音轨均为 48 kHz 16 位立体声 WAV。score.wav 长 25.6 秒，strike.wav 长 4 秒，sea.wav 长 9 秒。使用新音轨时需重新标记起音并相应更新验证参数。

## 造型参考

- [文化北路灯杆顶部的三角梅，澎湃新闻](https://www.thepaper.cn/newsDetail_forward_34332607)
- [儋州旅游路线，儋州市人民政府](https://www.danzhou.gov.cn/danzhou/ywdt/jrdz/202304/t20230427_3407063.html)
- [儋州概览，海南旅游官网](https://www.explorehainan.com/zh/tansuo/danzhou.shtml)
