#include <windows.h>
#include <iostream>
#include <vector>
#include <chrono>
#include <thread>
#include <cstdint>
#include <atomic>
#include <conio.h> // For _kbhit and _getch (Windows-specific)

// Configuration settings - adjust these for your trading platform
namespace Config {
    // Screen region to capture (the trading graph)
    constexpr int CAPTURE_LEFT = 100;    // X coordinate of capture region
    constexpr int CAPTURE_TOP = 100;     // Y coordinate of capture region
    constexpr int CAPTURE_WIDTH = 800;   // Width of capture region
    constexpr int CAPTURE_HEIGHT = 400;  // Height of capture region

    // Button coordinates for trading actions
    constexpr int BUY_BUTTON_X = 500;
    constexpr int BUY_BUTTON_Y = 600;
    constexpr int SELL_BUTTON_X = 600;
    constexpr int SELL_BUTTON_Y = 600;
    constexpr int CANCEL_BUTTON_X = 700;
    constexpr int CANCEL_BUTTON_Y = 600;

    // Timing settings (in milliseconds)
    constexpr int CAPTURE_INTERVAL_MS = 1000;  // How often to capture screen (1 second)
    constexpr int ACTION_DELAY_MS = 200;       // Delay between button presses
    constexpr int CLICK_DURATION_MS = 50;      // How long to hold mouse button down

    // Color tolerance for pixel matching (0-255)
    constexpr int COLOR_TOLERANCE = 30;

    // Expected color of the graph line (adjust to match your graph)
    // Format: RGB values
    constexpr int GRAPH_LINE_R = 0;    // Red component
    constexpr int GRAPH_LINE_G = 255;  // Green component
    constexpr int GRAPH_LINE_B = 0;    // Blue component
}

// Trading state
enum class OrderState {
    NONE,
    BUY_ACTIVE,
    SELL_ACTIVE
};

// Graph direction analysis result
enum class GraphDirection {
    UNKNOWN,
    HIGHER,
    LOWER,
    SAME
};

// Simple RGB pixel structure
struct Pixel {
    uint8_t r, g, b;

    bool operator==(const Pixel& other) const {
        return r == other.r && g == other.g && b == other.b;
    }

    bool colorMatch(const Pixel& other, int tolerance = Config::COLOR_TOLERANCE) const {
        return (abs(int(r) - int(other.r)) <= tolerance) &&
               (abs(int(g) - int(other.g)) <= tolerance) &&
               (abs(int(b) - int(other.b)) <= tolerance);
    }
};

// Screen capture class using GDI
class ScreenCapture {
public:
    ScreenCapture(int left, int top, int width, int height)
        : left_(left), top_(top), width_(width), height_(height) {
        // Create compatible DC and bitmap for capturing
        hdcScreen_ = GetDC(NULL);
        hdcMem_ = CreateCompatibleDC(hdcScreen_);
        hbmp_ = CreateCompatibleBitmap(hdcScreen_, width_, height_);
        SelectObject(hdcMem_, hbmp_);
    }

    ~ScreenCapture() {
        if (hbmp_) DeleteObject(hbmp_);
        if (hdcMem_) DeleteDC(hdcMem_);
        if (hdcScreen_) ReleaseDC(NULL, hdcScreen_);
    }

    // Capture the screen region and return pixel data
    std::vector<Pixel> capture() {
        // BitBlt screen region to our memory DC
        BitBlt(hdcMem_, 0, 0, width_, height_, hdcScreen_, left_, top_, SRCCOPY);

        // Get the bitmap data
        std::vector<Pixel> pixels(width_ * height_);
        if (!pixels.empty()) {
            GetBitmapBits(hbmp_, width_ * height_ * sizeof(Pixel), pixels.data());
        }
        return pixels;
    }

private:
    int left_, top_, width_, height_;
    HDC hdcScreen_ = nullptr;
    HDC hdcMem_ = nullptr;
    HBITMAP hbmp_ = nullptr;
};

// Mouse controller using SendInput
class MouseController {
public:
    // Move mouse to position and click
    static void click(int x, int y) {
        moveMouse(x, y);
        mouseDown();
        std::this_thread::sleep_for(std::chrono::milliseconds(Config::CLICK_DURATION_MS));
        mouseUp();
    }

    // Just move mouse (no click)
    static void moveMouse(int x, int y) {
        INPUT input = {0};
        input.type = INPUT_MOUSE;
        input.mi.dx = static_cast<LONG>((x * 65535) / GetSystemMetrics(SM_CXSCREEN));
        input.mi.dy = static_cast<LONG>((y * 65535) / GetSystemMetrics(SM_CYSCREEN));
        input.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE;
        SendInput(1, &input, sizeof(INPUT));
    }

private:
    static void mouseDown() {
        INPUT input = {0};
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
        SendInput(1, &input, sizeof(INPUT));
    }

    static void mouseUp() {
        INPUT input = {0};
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = MOUSEEVENTF_LEFTUP;
        SendInput(1, &input, sizeof(INPUT));
    }
};

// Shared state between trading thread and console interface
std::atomic<bool> g_running{true};
std::atomic<bool> g_paused{false};
std::atomic<int> g_captureIntervalMs{Config::CAPTURE_INTERVAL_MS};
std::atomic<int> g_colorTolerance{Config::COLOR_TOLERANCE};
std::atomic<int> g_buyButtonX{Config::BUY_BUTTON_X};
std::atomic<int> g_buyButtonY{Config::BUY_BUTTON_Y};
std::atomic<int> g_sellButtonX{Config::SELL_BUTTON_X};
std::atomic<int> g_sellButtonY{Config::SELL_BUTTON_Y};
std::atomic<int> g_cancelButtonX{Config::CANCEL_BUTTON_X};
std::atomic<int> g_cancelButtonY{Config::CANCEL_BUTTON_Y};
std::atomic<GraphDirection> g_lastDirection{GraphDirection::UNKNOWN};
std::atomic<OrderState> g_orderState{OrderState::NONE};

// Analyze if graph has moved up or down by comparing two frames
GraphDirection analyzeGraphMovement(const std::vector<Pixel>& frame1,
                                   const std::vector<Pixel>& frame2,
                                   int tolerance) {
    if (frame1.size() != frame2.size()) {
        return GraphDirection::UNKNOWN;
    }

    // Simple approach: find graph line pixels in each frame and compare average Y position
    // We'll scan for pixels that match the graph line color

    int sumY1 = 0, count1 = 0;
    int sumY2 = 0, count2 = 0;

    Pixel targetColor = {static_cast<uint8_t>(Config::GRAPH_LINE_R),
                        static_cast<uint8_t>(Config::GRAPH_LINE_G),
                        static_cast<uint8_t>(Config::GRAPH_LINE_B)};

    for (int y = 0; y < Config::CAPTURE_HEIGHT; ++y) {
        for (int x = 0; x < Config::CAPTURE_WIDTH; ++x) {
            size_t index = y * Config::CAPTURE_WIDTH + x;
            const Pixel& p1 = frame1[index];
            const Pixel& p2 = frame2[index];

            // Check if pixel matches graph line color in either frame
            if (p1.colorMatch(targetColor, tolerance) || p2.colorMatch(targetColor, tolerance)) {
                sumY1 += y;
                sumY2 += y;
                ++count1;
                ++count2;
            }
        }
    }

    if (count1 == 0 || count2 == 0) {
        // No graph line detected - assume no change
        return GraphDirection::SAME;
    }

    double avgY1 = static_cast<double>(sumY1) / count1;
    double avgY2 = static_cast<double>(sumY2) / count2;

    // Determine direction based on Y-axis movement
    // Note: In screen coordinates, Y increases downward
    // So if avgY2 < avgY1, the graph moved UP (higher value)
    // If avgY2 > avgY1, the graph moved DOWN (lower value)
    const double threshold = 2.0; // Minimum pixel movement to consider significant

    if (avgY2 < avgY1 - threshold) {
        return GraphDirection::HIGHER; // Graph moved up
    } else if (avgY2 > avgY1 + threshold) {
        return GraphDirection::LOWER;  // Graph moved down
    } else {
        return GraphDirection::SAME;   // No significant movement
    }
}

// Trading loop function to run in separate thread
void tradingLoop() {
    // Initialize screen capture with initial config values
    ScreenCapture capture(Config::CAPTURE_LEFT, Config::CAPTURE_TOP,
                         Config::CAPTURE_WIDTH, Config::CAPTURE_HEIGHT);

    // Capture initial frame
    std::vector<Pixel> lastFrame = capture.capture();

    std::cout << "Trading loop started. Press 'h' in console for help." << std::endl;

    // Main loop
    while (g_running.load(std::memory_order_relaxed)) {
        if (g_paused.load(std::memory_order_relaxed)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        // Wait for capture interval (using current value)
        std::this_thread::sleep_for(std::chrono::milliseconds(g_captureIntervalMs.load(std::memory_order_relaxed)));

        // Capture current frame
        std::vector<Pixel> currentFrame = capture.capture();

        // Analyze graph movement with current tolerance
        GraphDirection direction = analyzeGraphMovement(lastFrame, currentFrame, g_colorTolerance.load(std::memory_order_relaxed));

        // Update shared state for display
        g_lastDirection.store(direction, std::memory_order_relaxed);

        // Process based on direction and current state
        switch (direction) {
            case GraphDirection::HIGHER:
                if (g_orderState.load(std::memory_order_relaxed) == OrderState::NONE) {
                    // No existing order, place BUY order
                    MouseController::click(g_buyButtonX.load(std::memory_order_relaxed),
                                         g_buyButtonY.load(std::memory_order_relaxed));
                    g_orderState.store(OrderState::BUY_ACTIVE, std::memory_order_relaxed);

                    // Small delay after action
                    std::this_thread::sleep_for(std::chrono::milliseconds(g_captureIntervalMs.load(std::memory_order_relaxed) / 2)); // Half interval
                } else {
                    // Order exists, cancel it first
                    MouseController::click(g_cancelButtonX.load(std::memory_order_relaxed),
                                         g_cancelButtonY.load(std::memory_order_relaxed));

                    std::this_thread::sleep_for(std::chrono::milliseconds(g_captureIntervalMs.load(std::memory_order_relaxed) / 2));

                    // Then place new BUY order
                    MouseController::click(g_buyButtonX.load(std::memory_order_relaxed),
                                         g_buyButtonY.load(std::memory_order_relaxed));
                    g_orderState.store(OrderState::BUY_ACTIVE, std::memory_order_relaxed);

                    std::this_thread::sleep_for(std::chrono::milliseconds(g_captureIntervalMs.load(std::memory_order_relaxed) / 2));
                }
                break;

            case GraphDirection::LOWER:
                if (g_orderState.load(std::memory_order_relaxed) == OrderState::NONE) {
                    // No existing order, place SELL order
                    MouseController::click(g_sellButtonX.load(std::memory_order_relaxed),
                                         g_sellButtonY.load(std::memory_order_relaxed));
                    g_orderState.store(OrderState::SELL_ACTIVE, std::memory_order_relaxed);

                    // Small delay after action
                    std::this_thread::sleep_for(std::chrono::milliseconds(g_captureIntervalMs.load(std::memory_order_relaxed) / 2));
                } else {
                    // Order exists, cancel it first
                    MouseController::click(g_cancelButtonX.load(std::memory_order_relaxed),
                                         g_cancelButtonY.load(std::memory_order_relaxed));

                    std::this_thread::sleep_for(std::chrono::milliseconds(g_captureIntervalMs.load(std::memory_order_relaxed) / 2));

                    // Then place new SELL order
                    MouseController::click(g_sellButtonX.load(std::memory_order_relaxed),
                                         g_sellButtonY.load(std::memory_order_relaxed));
                    g_orderState.store(OrderState::SELL_ACTIVE, std::memory_order_relaxed);

                    std::this_thread::sleep_for(std::chrono::milliseconds(g_captureIntervalMs.load(std::memory_order_relaxed) / 2));
                }
                break;

            case GraphDirection::SAME:
                // std::cout << "Graph unchanged" << std::endl;
                break;

            case GraphDirection::UNKNOWN:
                // std::cout << "Unable to determine graph direction" << std::endl;
                break;
        }

        // Update last frame for next iteration
        lastFrame = std::move(currentFrame);
    }

    std::cout << "Trading loop stopped." << std::endl;
}

// Console interface function
void consoleInterface() {
    std::cout << "Forex Trading Bot Console Interface" << std::endl;
    std::cout << "Type 'h' for help, 'q' to quit" << std::endl;

    while (g_running.load(std::memory_order_relaxed)) {
        if (_kbhit()) {
            char ch = _getch();
            ch = tolower(ch);

            switch (ch) {
                case 'h': // Help
                    std::cout << "\n=== Forex Trading Bot Help ===" << std::endl;
                    std::cout << "p - Pause/Resume trading" << std::endl;
                    std::cout << "s - Show current status" << std::endl;
                    std::cout << "c - Change capture interval (ms)" << std::endl;
                    std::cout << "t - Change color tolerance (0-255)" << std::endl;
                    std::cout << "b - Change button coordinates" << std::endl;
                    std::cout << "q - Quit application" << std::endl;
                    std::cout << "h - Show this help" << std::endl;
                    std::cout << "=============================\n" << std::endl;
                    break;

                case 'p': // Pause/Resume
                    g_paused.store(!g_paused.load(std::memory_order_relaxed), std::memory_order_relaxed);
                    std::cout << (g_paused.load() ? "Trading PAUSED" : "Trading RESUMED") << std::endl;
                    break;

                case 's': // Show status
                    std::cout << "\n--- Current Status ---" << std::endl;
                    std::cout << "Paused: " << (g_paused.load() ? "YES" : "NO") << std::endl;

                    auto dir = g_lastDirection.load(std::memory_order_relaxed);
                    std::string dirStr;
                    switch (dir) {
                        case GraphDirection::HIGHER: dirStr = "HIGHER"; break;
                        case GraphDirection::LOWER: dirStr = "LOWER"; break;
                        case GraphDirection::SAME: dirStr = "SAME"; break;
                        case GraphDirection::UNKNOWN: dirStr = "UNKNOWN"; break;
                    }
                    std::cout << "Last Graph Direction: " << dirStr << std::endl;

                    auto state = g_orderState.load(std::memory_order_relaxed);
                    std::string stateStr;
                    switch (state) {
                        case OrderState::NONE: stateStr = "NONE"; break;
                        case OrderState::BUY_ACTIVE: stateStr = "BUY_ACTIVE"; break;
                        case OrderState::SELL_ACTIVE: stateStr = "SELL_ACTIVE"; break;
                    }
                    std::cout << "Order State: " << stateStr << std::endl;

                    std::cout << "Capture Interval: " << g_captureIntervalMs.load() << " ms" << std::endl;
                    std::cout << "Color Tolerance: " << g_colorTolerance.load() << std::endl;
                    std::cout << "Buy Button: (" << g_buyButtonX.load() << ", " << g_buyButtonY.load() << ")" << std::endl;
                    std::cout << "Sell Button: (" << g_sellButtonX.load() << ", " << g_sellButtonY.load() << ")" << std::endl;
                    std::cout << "Cancel Button: (" << g_cancelButtonX.load() << ", " << g_cancelButtonY.load() << ")" << std::endl;
                    std::cout << "----------------------\n" << std::endl;
                    break;

                case 'c': // Change capture interval
                    std::cout << "Enter new capture interval in milliseconds (current: "
                              << g_captureIntervalMs.load() << "): ";
                    int newInterval;
                    std::cin >> newInterval;
                    if (newInterval > 0) {
                        g_captureIntervalMs.store(newInterval, std::memory_order_relaxed);
                        std::cout << "Capture interval set to " << newInterval << " ms" << std::endl;
                    } else {
                        std::cout << "Invalid value. Keeping current setting." << std::endl;
                    }
                    // Clear any remaining input
                    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                    break;

                case 't': // Change color tolerance
                    std::cout << "Enter new color tolerance (0-255, current: "
                              << g_colorTolerance.load() << "): ";
                    int newTolerance;
                    std::cin >> newTolerance;
                    if (newTolerance >= 0 && newTolerance <= 255) {
                        g_colorTolerance.store(newTolerance, std::memory_order_relaxed);
                        std::cout << "Color tolerance set to " << newTolerance << std::endl;
                    } else {
                        std::cout << "Invalid value. Keeping current setting." << std::endl;
                    }
                    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                    break;

                case 'b': // Change button coordinates
                    std::cout << "\n--- Change Button Coordinates ---" << std::endl;
                    std::cout << "Enter BUY button X (current: " << g_buyButtonX.load() << "): ";
                    std::cin >> g_buyButtonX;
                    std::cout << "Enter BUY button Y (current: " << g_buyButtonY.load() << "): ";
                    std::cin >> g_buyButtonY;
                    std::cout << "Enter SELL button X (current: " << g_sellButtonX.load() << "): ";
                    std::cin >> g_sellButtonX;
                    std::cout << "Enter SELL button Y (current: " << g_sellButtonY.load() << "): ";
                    std::cin >> g_sellButtonY;
                    std::cout << "Enter CANCEL button X (current: " << g_cancelButtonX.load() << "): ";
                    std::cin >> g_cancelButtonX;
                    std::cout << "Enter CANCEL button Y (current: " << g_cancelButtonY.load() << "): ";
                    std::cin >> g_cancelButtonY;
                    std::cout << "Button coordinates updated.\n" << std::endl;
                    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                    break;

                case 'q': // Quit
                    std::cout << "Shutting down..." << std::endl;
                    g_running.store(false, std::memory_order_relaxed);
                    break;

                default:
                    if (ch != '\r' && ch != '\n') { // Ignore enter key
                        std::cout << "Unknown command: '" << ch << "'. Press 'h' for help." << std::endl;
                    }
                    break;
            }
        }

        // Small sleep to reduce CPU usage when no key is pressed
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

int main() {
    std::cout << "Forex Trading Bot Starting..." << std::endl;
    std::cout << "Capture region: (" << Config::CAPTURE_LEFT << ", " << Config::CAPTURE_TOP
              << ") size: " << Config::CAPTURE_WIDTH << "x" << Config::CAPTURE_HEIGHT << std::endl;

    // Start trading loop in separate thread
    std::thread tradingThread(tradingLoop);

    // Run console interface in main thread
    consoleInterface();

    // Wait for trading thread to finish
    if (tradingThread.joinable()) {
        tradingThread.join();
    }

    std::cout << "Application terminated." << std::endl;
    return 0;
}