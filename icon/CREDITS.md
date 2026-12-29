# Cruiser: Saltbay app icon

The twin sails are original artwork for Cruiser: Saltbay. [icon.svg](icon.svg)
keeps the colours, spacing and rounded corners of the [website icon](https://github.com/m-brtn/cruiser-site/blob/8ce219d/public/mark.svg)
at 1024 × 1024.

The iOS asset catalog and the macOS icon set use [icon.png](icon.png).
Fill the corners with the same navy as the [Saltwind touch icon](https://github.com/m-brtn/saltmarsh/blob/c964457/Library/icons/apple-touch-icon.png)
to give both builds an opaque square. To export it with librsvg, run this from the repository root.

```sh
rsvg-convert -b '#09202b' icon/icon.svg -o icon/icon.png
```
