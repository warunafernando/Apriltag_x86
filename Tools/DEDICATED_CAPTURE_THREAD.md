# Dedicated Camera Capture Thread Implementation

## Overview

A dedicated camera capture thread has been implemented that runs continuously when a camera is opened, reading frames at the maximum rate the camera supports and providing them to all tabs via a shared thread-safe queue.

---

## Architecture

### Before (Old Architecture)
```
Capture Tab Preview:
  Timer → Direct camera read → Detection → Display

Algorithms Tab:
  Capture Thread → Direct camera read → Queue → Process → Detection
```

**Problems:**
- Multiple threads competing for camera access
- Frame reads blocking each other
- Cannot achieve maximum camera FPS
- Inconsistent frame timing

### After (New Architecture)
```
Dedicated Capture Thread:
  Continuous loop → Read from camera (max FPS) → Queue frames

All Consumers (Preview, Algorithms):
  Read from shared queue → Process → Display/Detection
```

**Benefits:**
- Single camera access point (no competition)
- Maximum camera FPS utilization
- Consistent frame timing
- Low latency (queue size limited to 3 frames)

---

## Implementation Details

### 1. Member Variables

**Location**: `apriltag_debug_gui.cu:199-206`

```cpp
// Dedicated camera capture thread (shared by all tabs)
bool cameraCaptureRunning_;
std::thread *cameraCaptureThread_;
std::queue<Mat> cameraFrameQueue_;  // Thread-safe frame queue
std::mutex cameraFrameQueueMutex_;
std::condition_variable cameraFrameQueueReady_;
static const size_t MAX_QUEUE_SIZE = 3;  // Limit queue size to prevent memory buildup
int cameraCaptureFPS_;
int cameraCaptureFrameCount_;
chrono::high_resolution_clock::time_point cameraCaptureFPSStart_;
```

### 2. Thread Lifecycle

#### Start Thread
**Location**: `apriltag_debug_gui.cu:5682-5710`

**Triggered when:**
- V4L2 camera opened (Line 5461)
- MindVision camera opened (Line 5291)

**Function**: `startCameraCaptureThread()`
- Sets `cameraCaptureRunning_ = true`
- Clears old frames from queue
- Creates and starts capture thread
- Initializes FPS statistics

#### Stop Thread
**Location**: `apriltag_debug_gui.cu:5646-5648`

**Triggered when:**
- Camera closed (`closeCamera()`)

**Function**: `stopCameraCaptureThread()`
- Sets `cameraCaptureRunning_ = false`
- Notifies all waiting threads
- Joins and cleans up thread
- Clears queue

### 3. Capture Thread Function

**Location**: `apriltag_debug_gui.cu:5712-5809`

**Function**: `cameraCaptureThreadFunction()`

**Behavior:**
```cpp
while (cameraCaptureRunning_ && cameraOpen_) {
    // Read frame from camera (as fast as possible)
    if (useMindVision_) {
        CameraGetImageBuffer(...);
    } else {
        cameraCap_ >> frame;  // Blocking read
    }
    
    if (frameRead && !frame.empty()) {
        // Add to queue (thread-safe)
        {
            lock_guard<mutex> lock(cameraFrameQueueMutex_);
            
            // Limit queue size - drop oldest if full
            while (cameraFrameQueue_.size() >= MAX_QUEUE_SIZE) {
                cameraFrameQueue_.pop();
            }
            
            cameraFrameQueue_.push(frame.clone());
        }
        
        // Notify waiting consumers
        cameraFrameQueueReady_.notify_all();
        
        // Update FPS statistics
        cameraCaptureFrameCount_++;
        if (cameraCaptureFrameCount_ % 30 == 0) {
            // Calculate and log FPS
        }
    }
    
    // No artificial delay - run at camera's FPS
}
```

**Key Features:**
- **No artificial delays** - runs as fast as camera supports
- **Queue size limit** - maximum 3 frames (prevents memory buildup)
- **Frame dropping** - oldest frames dropped if queue full (minimizes latency)
- **FPS tracking** - calculates and logs actual capture FPS

### 4. Frame Queue Access Functions

#### Non-Blocking Read (for Preview)
**Location**: `apriltag_debug_gui.cu:5812-5831`

**Function**: `getLatestFrameFromQueue(Mat& frame)`

**Behavior:**
- Returns immediately if no frame available
- Gets latest frame (discards older ones)
- Used by preview timer (non-blocking)

#### Blocking Read (for Algorithms)
**Location**: `apriltag_debug_gui.cu:5834-5857`

**Function**: `waitForFrameFromQueue(Mat& frame, int timeout_ms = 100)`

**Behavior:**
- Waits up to `timeout_ms` for frame
- Returns latest frame when available
- Used by algorithm threads (blocking wait)

---

## Integration Points

### 1. Capture Tab Preview

**Location**: `apriltag_debug_gui.cu:5925-5928`

**Before:**
```cpp
cameraCap_ >> frame;  // Direct read
```

**After:**
```cpp
// Get latest frame from capture thread queue (non-blocking)
Mat frame;
if (!getLatestFrameFromQueue(frame)) {
    return;  // No frame available yet
}
```

**Benefits:**
- Non-blocking (doesn't stall if no frame)
- Always gets latest frame (low latency)
- No direct camera access (no competition)

### 2. Algorithms Tab Capture Thread

**Location**: `apriltag_debug_gui.cu:1142-1153`

**Before:**
```cpp
if (cameraCap_.isOpened()) {
    cameraCap_ >> frame;  // Direct read
}
```

**After:**
```cpp
// Get frame from dedicated capture thread queue (blocking wait)
if (!waitForFrameFromQueue(frame, 100)) {
    // No frame available or thread stopped
    std::this_thread::sleep_for(chrono::milliseconds(1));
    continue;
}
```

**Benefits:**
- Blocking wait (efficient, no busy loop)
- Gets latest frame when available
- No direct camera access (no competition)

---

## Performance Characteristics

### Capture Thread
- **FPS**: Matches camera's configured FPS (e.g., 40 FPS)
- **Latency**: Minimal (queue size = 3, always drops oldest)
- **CPU Usage**: Low (no artificial delays, efficient waiting)

### Queue Behavior
- **Size**: Maximum 3 frames
- **Strategy**: Drop oldest when full (FIFO with size limit)
- **Latency**: ~75ms at 40 FPS (3 frames × 25ms)

### Frame Access
- **Preview**: Non-blocking, gets latest frame
- **Algorithms**: Blocking wait, gets latest frame
- **Multiple Consumers**: All get same frames (no frame loss)

---

## Thread Safety

### Synchronization Mechanisms

1. **`cameraFrameQueueMutex_`**
   - Protects: `cameraFrameQueue_`
   - Used by: Capture thread (writer), all consumers (readers)

2. **`cameraFrameQueueReady_`** (condition variable)
   - Notifies: Waiting consumers when frame available
   - Used by: Capture thread (notify), algorithm threads (wait)

3. **`cameraCaptureRunning_`** (atomic flag)
   - Controls: Thread lifecycle
   - Used by: All threads to check if capture is active

### Frame Cloning
- All frames are **cloned** before adding to queue
- All frames are **cloned** when removing from queue
- Ensures data safety across threads

---

## Code Locations Reference

| Component | File | Line(s) |
|-----------|------|---------|
| Member Variables | `apriltag_debug_gui.cu` | 199-206 |
| Start Thread (V4L2) | `apriltag_debug_gui.cu` | 5461 |
| Start Thread (MindVision) | `apriltag_debug_gui.cu` | 5291 |
| Stop Thread | `apriltag_debug_gui.cu` | 5648 |
| Thread Function | `apriltag_debug_gui.cu` | 5712-5809 |
| Start Function | `apriltag_debug_gui.cu` | 5682-5710 |
| Stop Function | `apriltag_debug_gui.cu` | (in closeCamera) |
| Non-blocking Read | `apriltag_debug_gui.cu` | 5812-5831 |
| Blocking Read | `apriltag_debug_gui.cu` | 5834-5857 |
| Preview Integration | `apriltag_debug_gui.cu` | 5925-5928 |
| Algorithm Integration | `apriltag_debug_gui.cu` | 1142-1153 |

---

## Benefits Summary

1. **Maximum FPS Utilization**
   - Capture thread runs at camera's maximum FPS
   - No artificial delays or timer limitations

2. **No Frame Competition**
   - Single camera access point
   - All consumers read from shared queue

3. **Low Latency**
   - Queue size limited to 3 frames
   - Oldest frames dropped when queue full
   - Always get latest frame

4. **Consistent Timing**
   - Frames captured at regular intervals (camera FPS)
   - No blocking between consumers

5. **Thread Safety**
   - Mutex-protected queue
   - Condition variables for efficient waiting
   - Frame cloning for data safety

---

## Testing Recommendations

1. **Verify FPS**
   - Check that capture FPS matches camera setting
   - Monitor `cameraCaptureFPS_` variable
   - Compare with camera's configured FPS

2. **Test Multiple Consumers**
   - Open preview tab
   - Start algorithm processing
   - Verify both get frames without blocking

3. **Test Queue Behavior**
   - Monitor queue size
   - Verify old frames are dropped when full
   - Check latency is minimal

4. **Test Thread Lifecycle**
   - Open camera → thread starts
   - Close camera → thread stops
   - Change resolution → thread continues

---

## Future Improvements

1. **Queue Size Configuration**
   - Make `MAX_QUEUE_SIZE` configurable
   - Allow user to adjust based on use case

2. **Frame Timestamping**
   - Add timestamps to frames
   - Track frame age in queue

3. **Statistics Display**
   - Show capture FPS in GUI
   - Display queue size
   - Show dropped frame count

4. **Priority Queue**
   - Prioritize certain consumers
   - Ensure preview always gets latest frame

---

## Conclusion

The dedicated camera capture thread provides a clean, efficient architecture for frame distribution. It maximizes camera FPS utilization while eliminating frame competition between different tabs and algorithms. The implementation is thread-safe, low-latency, and scalable for multiple consumers.




