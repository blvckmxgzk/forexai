# Forex Trading Bot

A lightweight, highly optimized C++ program that automates Forex trading on low-end devices by analyzing screen pixels and executing mouse macros.

## Features

- Screen capture using Windows GDI (no heavy OpenCV dependency)
- Basic pixel-based graph movement detection
- Mouse automation using Windows SendInput API
- Configurable screen regions, button coordinates, and timing
- Order state tracking to prevent conflicting trades
- Low CPU/RAM usage suitable for low-end devices

## Requirements

- Windows operating system
- C++ compiler (MinGW, Visual Studio, etc.)
- No external libraries required (uses only Windows API)

## Configuration

Edit the `Config` namespace in `forex_bot.cpp` to match your trading platform:

### Screen Capture Region
```cpp
constexpr int CAPTURE_LEFT = 100;    // X coordinate of capture region
constexpr int CAPTURE_TOP = 100;     // Y coordinate of capture region
constexpr int CAPTURE_WIDTH = 800;   // Width of capture region
constexpr int CAPTURE_HEIGHT = 400;  // Height of capture region
```

### Button Coordinates
```cpp
constexpr int BUY_BUTTON_X = 500;
constexpr int BUY_BUTTON_Y = 600;
constexpr int SELL_BUTTON_X = 600;
constexpr int SELL_BUTTON_Y = 600;
constexpr int CANCEL_BUTTON_X = 700;
constexpr int CANCEL_BUTTON_Y = 600;
```

### Timing Settings (milliseconds)
```cpp
constexpr int CAPTURE_INTERVAL_MS = 1000;  // How often to capture screen (1 second)
constexpr int ACTION_DELAY_MS = 200;   // Delay between button presses
constexpr int CLICK_DURATION_MS = 50;  // How long to hold mouse button down
```

### Graph Detection
```cpp
constexpr int COLOR_TOLERANCE = 30;    // Color matching tolerance (0-255)

// Expected color of the graph line (adjust to match your graph)
constexpr int GRAPH_LINE_R = 0;    // Red component
constexpr int GRAPH_LINE_G = 255;  // Green component
constexpr int GRAPH_LINE_B = 0;    // Blue component
```

## Building

### Using MinGW (g++)
```bash
g++ -std=c++17 -O2 -Wall forex_bot.cpp -o forex_bot.exe -lgdi32
```

### Using Visual Studio
1. Create a new Console Application project
2. Add `forex_bot.cpp` to the project
3. Link with gdi32.lib
4. Build in Release mode for optimization

## Usage

1. Configure the settings in `forex_bot.cpp` to match your trading platform
2. Compile the program
3. Run the executable (may require administrator privileges for screen capture/mouse control)
4. Position your trading platform's graph within the configured capture region
5. The bot will automatically detect graph movements and execute trades

## How It Works

1. **Screen Capture**: Uses GDI to capture a specified screen region at 1-second intervals
2. **Graph Analysis**: Compares current frame with previous frame to detect vertical movement of the graph line
3. **Trading Logic**: 
   - If graph moves higher and no order exists → Place BUY order
   - If graph moves lower and no order exists → Place SELL order
   - If order exists → Cancel current order, then place new order based on graph direction
4. **Mouse Control**: Uses Windows SendInput API to move cursor and click buttons at configured coordinates

## Performance Notes

- Designed for minimal CPU/GPU usage
- Uses raw bitmap processing instead of heavy computer vision libraries
- Memory efficient: only stores two frames for comparison
- Low-frequency polling (1 second) reduces system load

## ⚠️ Important Disclaimer

This is a demonstration implementation. Screen-scraping and mouse automation for trading is:
- **Highly brittle**: Sensitive to screen resolution, theme changes, overlapping windows
- **Potentially risky**: May result in unintended trades due to false positives
- **Subject to latency**: May not be suitable for high-frequency trading
- **Possibly against terms of service**: Check your trading platform's policies

Use at your own risk. Consider using official APIs provided by your trading platform instead.# forexai
