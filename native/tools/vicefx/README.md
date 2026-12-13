# ViceFX art

- `logo.svg`: the logo (512 px). `docs/readme/vicefx-logo.png` is it drawn by Edge; the Payload Manager icon in
  `icons.json` is that PNG at 128 px, 256 colours (under the 12,288-character limit).
- `social.html`: the banner at the top of the README (`docs/readme/fsr4/banner.png`) and the repo's social preview
  (`docs/social-preview.png`), 1280 x 640.

Draw them with headless Edge, for example:

    msedge --headless=new --hide-scrollbars --force-device-scale-factor=1 --window-size=1280,640 --screenshot=out.png file:///<path>/social.html
    msedge --headless=new --hide-scrollbars --default-background-color=00000000 --window-size=512,512 --screenshot=logo.png file:///<path>/logo.svg
