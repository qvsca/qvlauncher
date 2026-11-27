# QVLauncher Program Info

This is QVLauncher's program info which contains information about:

- Application name and logo (and branding in general)
- Various URLs and API endpoints
- Desktop file

The logo files (`org.qvlauncher.QVLauncher.svg`, `_256.png`, `qvlauncher.ico`, `qvlauncher.icns`)
are generated from one geometry definition by `genlogo.py`:

    uvx --with pillow python program_info/genlogo.py
