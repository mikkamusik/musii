# MIKKA – Train to the Club (Musikvideo)

Prozedurale 3D-Szene (three.js), 16 Takte bei 130 BPM, 25 fps.

```sh
npm i --prefix /tmp/three three@0.170
THREE_DIR=/tmp/three/node_modules/three node render.mjs /tmp/frames --sub 6
ffmpeg -framerate 25 -i /tmp/frames/%05d.jpg -i track.wav -c:v libx264 -crf 16 -pix_fmt yuv420p -c:a aac -b:a 320k -shortest video.mp4
```

Playwright mit Chromium wird benötigt. Tempo: `BPM` in `scene.js`. Einzelbilder testen: `--frames 230,512`.
