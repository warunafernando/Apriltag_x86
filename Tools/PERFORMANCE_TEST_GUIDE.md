# Performance Test Guide

## Build Status
✅ Executable built successfully: `build/bin/apriltag_debug_gui` (18MB)

## How to Test

1. **Run the application:**
   ```bash
   cd /home/nav/Apriltag/HybridNew/Tools
   ./build/bin/apriltag_debug_gui
   ```

2. **Open camera and set to 50 FPS:**
   - Select your camera from the dropdown
   - Select a mode that supports 50 FPS (e.g., "1920x1200 @50 FPS")
   - Wait for camera to open

3. **Start algorithm:**
   - Go to "Algorithms" tab
   - Select "CPU AprilTag" or "Fast AprilTag"
   - Click "Start"

4. **Monitor console output** - You should see diagnostic messages:

## Expected Diagnostic Output

### Every 30 frames (first 10 times):
```
=== Algorithm Capture Thread Performance ===
Read FPS: XX.X
Average read time: X.X ms
Camera capture FPS: XX
Queue size: X/3
Process thread lock: Available (or BUSY)
===========================================
```

### Every 100 frames:
```
Queue stats - Avg wait: X.X ms, Empty: XX.X%
```

### If issues detected:
```
WARNING: Camera capture thread may be slow or queue is often empty
Camera FPS: XX Expected: 50
```

## What to Look For

### ✅ Good Performance (50 FPS):
- **Read FPS**: ~45-50 FPS
- **Camera capture FPS**: ~50 FPS
- **Queue size**: 1-3 frames (not empty)
- **Average read time**: < 2ms
- **Queue wait**: < 5ms average
- **Empty %**: < 20%
- **Process thread lock**: Usually "Available"

### ⚠️ Issues to Identify:

1. **Camera capture thread slow:**
   - Camera capture FPS < 50
   - Queue often empty (> 50%)
   - Queue wait time high (> 10ms)

2. **Process thread blocking:**
   - Process thread lock often "BUSY"
   - Many frames dropped
   - Read FPS lower than Camera FPS

3. **Queue bottleneck:**
   - Queue size always 0
   - High empty percentage
   - High wait times

## Performance Targets

| Metric | Target | Warning Threshold |
|--------|--------|-------------------|
| Read FPS | 45-50 | < 40 |
| Camera FPS | 50 | < 45 |
| Queue size | 1-3 | 0 (often) |
| Read time | < 2ms | > 5ms |
| Queue wait | < 5ms | > 10ms |
| Empty % | < 20% | > 50% |

## Troubleshooting

### If Read FPS is low (< 40):
1. Check "Camera capture FPS" - if low, camera thread is the issue
2. Check "Queue size" - if often 0, camera isn't adding frames fast enough
3. Check "Process thread lock" - if often BUSY, fisheye correction is blocking

### If Camera FPS is low:
- Verify camera mode is set to 50 FPS
- Check camera driver/hardware limitations
- Verify `CAP_PROP_BUFFERSIZE` is set to 1

### If many frames dropped:
- Process thread (fisheye correction) is too slow
- Consider disabling fisheye correction for testing
- Check if detection thread is blocking process thread

## Next Steps

After running the test, share:
1. The diagnostic output from console
2. The FPS values shown in the GUI
3. Any WARNING messages

This will help identify the exact bottleneck.




