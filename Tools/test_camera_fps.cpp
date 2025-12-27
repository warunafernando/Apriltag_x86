#include <opencv2/opencv.hpp>
#include <iostream>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

using namespace cv;
using namespace std;
using namespace chrono;

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cerr << "Usage: " << argv[0] << " <camera_index_or_path> [width] [height] [fps]" << endl;
        cerr << "Example: " << argv[0] << " 2 1920 1200 50" << endl;
        cerr << "Example: " << argv[0] << " /dev/video2 1920 1200 50" << endl;
        return 1;
    }
    
    string camera_arg = argv[1];
    int target_width = argc > 2 ? atoi(argv[2]) : 1920;
    int target_height = argc > 3 ? atoi(argv[3]) : 1200;
    int target_fps = argc > 4 ? atoi(argv[4]) : 50;
    
    // Determine device path
    string device_path;
    int camera_index = -1;
    if (camera_arg.find("/dev/video") == 0) {
        // Direct device path
        device_path = camera_arg;
        // Extract index from path
        string index_str = camera_arg.substr(10);
        camera_index = atoi(index_str.c_str());
    } else {
        // Camera index
        camera_index = atoi(camera_arg.c_str());
        char path_buf[256];
        snprintf(path_buf, sizeof(path_buf), "/dev/video%d", camera_index);
        device_path = path_buf;
    }
    
    cout << "Opening camera " << device_path << " (index " << camera_index << ") at " 
         << target_width << "x" << target_height << "@" << target_fps << "fps" << endl;
    
    // First, try to close any existing connections to the device
    cout << "\n=== Step 0: Closing any existing connections ===" << endl;
    char close_cmd[512];
    snprintf(close_cmd, sizeof(close_cmd), 
             "fuser -k %s 2>/dev/null", device_path.c_str());
    system(close_cmd);
    usleep(500000); // Wait 500ms for device to be released
    
    cout << "\n=== Step 1: Setting format and FPS via v4l2-ctl (BEFORE opening camera) ===" << endl;
    
    // Set format via v4l2-ctl
    char format_cmd[512];
    snprintf(format_cmd, sizeof(format_cmd), 
             "v4l2-ctl --device=%s --set-fmt-video=width=%d,height=%d,pixelformat=YUYV",
             device_path.c_str(), target_width, target_height);
    cout << "Running: " << format_cmd << endl;
    int ret = system(format_cmd);
    if (ret != 0) {
        cout << "WARNING: Format command returned " << ret << endl;
    }
    
    // Set FPS via v4l2-ctl
    char fps_cmd[256];
    snprintf(fps_cmd, sizeof(fps_cmd), 
             "v4l2-ctl --device=%s --set-parm=%d",
             device_path.c_str(), target_fps);
    cout << "Running: " << fps_cmd << endl;
    ret = system(fps_cmd);
    if (ret != 0) {
        cout << "WARNING: FPS command returned " << ret << endl;
    }
    
    // Verify FPS setting
    char verify_cmd[256];
    snprintf(verify_cmd, sizeof(verify_cmd), 
             "v4l2-ctl --device=%s --get-parm",
             device_path.c_str());
    cout << "Running: " << verify_cmd << endl;
    FILE* fp = popen(verify_cmd, "r");
    if (fp) {
        char buffer[1024];
        while (fgets(buffer, sizeof(buffer), fp)) {
            cout << "  " << buffer;
        }
        pclose(fp);
    }
    
    cout << "\n=== Step 2: Opening camera with OpenCV ===" << endl;
    
    VideoCapture cap;
    // Try opening by device path first (more reliable)
    if (!cap.open(device_path)) {
        // Fallback to index
        if (!cap.open(camera_index)) {
            cerr << "ERROR: Failed to open camera " << device_path << " (index " << camera_index << ")" << endl;
            return 1;
        }
    }
    
    cout << "\n=== Step 3: Setting properties via OpenCV ===" << endl;
    
    // Set buffer size to 1 for low latency
    cap.set(CAP_PROP_BUFFERSIZE, 1);
    
    // Set resolution
    cap.set(CAP_PROP_FRAME_WIDTH, target_width);
    cap.set(CAP_PROP_FRAME_HEIGHT, target_height);
    
    // Set FPS
    cap.set(CAP_PROP_FPS, target_fps);
    
    // Give camera time to apply settings
    usleep(200000); // 200ms
    
    // Verify settings
    double actual_width = cap.get(CAP_PROP_FRAME_WIDTH);
    double actual_height = cap.get(CAP_PROP_FRAME_HEIGHT);
    double actual_fps = cap.get(CAP_PROP_FPS);
    
    cout << "Requested: " << target_width << "x" << target_height << "@" << target_fps << "fps" << endl;
    cout << "OpenCV reports: " << actual_width << "x" << actual_height << "@" << actual_fps << "fps" << endl;
    
    if (abs(actual_fps - target_fps) > 1.0) {
        cout << "WARNING: FPS mismatch! Requested " << target_fps << " but got " << actual_fps << endl;
    }
    
    cout << "\n=== Step 4: Reading frames and measuring FPS ===" << endl;
    cout << "Reading frames for 5 seconds..." << endl;
    
    Mat frame;
    int frame_count = 0;
    auto start_time = high_resolution_clock::now();
    auto last_log_time = start_time;
    int last_log_count = 0;
    
    // Warm-up: read a few frames first
    for (int i = 0; i < 5; i++) {
        cap >> frame;
        if (frame.empty()) {
            cerr << "ERROR: Failed to read frame during warm-up" << endl;
            return 1;
        }
    }
    
    cout << "Warm-up complete. Starting measurement..." << endl;
    start_time = high_resolution_clock::now();
    last_log_time = start_time;
    frame_count = 0;
    last_log_count = 0;
    
    const int test_duration_seconds = 5;
    auto end_time = start_time + seconds(test_duration_seconds);
    
    vector<double> frame_times;
    frame_times.reserve(target_fps * test_duration_seconds);
    
    while (high_resolution_clock::now() < end_time) {
        auto frame_start = high_resolution_clock::now();
        cap >> frame;
        auto frame_end = high_resolution_clock::now();
        
        if (frame.empty()) {
            cerr << "ERROR: Failed to read frame" << endl;
            continue;
        }
        
        double frame_time_ms = duration<double, milli>(frame_end - frame_start).count();
        frame_times.push_back(frame_time_ms);
        
        frame_count++;
        
        // Log progress every second
        auto now = high_resolution_clock::now();
        double elapsed = duration<double>(now - last_log_time).count();
        if (elapsed >= 1.0) {
            int frames_this_second = frame_count - last_log_count;
            double instant_fps = frames_this_second / elapsed;
            cout << "  " << frame_count << " frames, instant FPS: " << instant_fps 
                 << ", avg frame time: " << frame_time_ms << "ms" << endl;
            last_log_time = now;
            last_log_count = frame_count;
        }
    }
    
    auto total_time = high_resolution_clock::now();
    double total_elapsed = duration<double>(total_time - start_time).count();
    double average_fps = frame_count / total_elapsed;
    
    cout << "\n=== Results ===" << endl;
    cout << "Total frames: " << frame_count << endl;
    cout << "Total time: " << total_elapsed << " seconds" << endl;
    cout << "Average FPS: " << average_fps << endl;
    cout << "Target FPS: " << target_fps << endl;
    cout << "FPS ratio: " << (average_fps / target_fps * 100.0) << "%" << endl;
    
    if (!frame_times.empty()) {
        // Calculate statistics
        double min_time = *min_element(frame_times.begin(), frame_times.end());
        double max_time = *max_element(frame_times.begin(), frame_times.end());
        double sum_time = 0;
        for (double t : frame_times) {
            sum_time += t;
        }
        double avg_time = sum_time / frame_times.size();
        
        cout << "\nFrame read time statistics:" << endl;
        cout << "  Min: " << min_time << " ms" << endl;
        cout << "  Max: " << max_time << " ms" << endl;
        cout << "  Avg: " << avg_time << " ms" << endl;
        cout << "  Expected for " << target_fps << " FPS: " << (1000.0 / target_fps) << " ms" << endl;
        
        // Count slow frames
        double expected_time = 1000.0 / target_fps;
        int slow_frames = 0;
        for (double t : frame_times) {
            if (t > expected_time * 1.5) {  // 50% slower than expected
                slow_frames++;
            }
        }
        cout << "  Slow frames (>" << (expected_time * 1.5) << "ms): " << slow_frames 
             << " (" << (slow_frames * 100.0 / frame_times.size()) << "%)" << endl;
    }
    
    // Try alternative: close and reopen camera
    cout << "\n=== Step 5: Testing with camera reopen ===" << endl;
    cap.release();
    usleep(500000); // 500ms
    
    VideoCapture cap2;
    if (!cap2.open(device_path)) {
        if (!cap2.open(camera_index)) {
            cerr << "ERROR: Failed to reopen camera" << endl;
            return 1;
        }
    }
    
    // Set format and FPS again
    system(format_cmd);
    system(fps_cmd);
    
    cap2.set(CAP_PROP_BUFFERSIZE, 1);
    cap2.set(CAP_PROP_FRAME_WIDTH, target_width);
    cap2.set(CAP_PROP_FRAME_HEIGHT, target_height);
    cap2.set(CAP_PROP_FPS, target_fps);
    
    usleep(200000);
    
    double actual_fps2 = cap2.get(CAP_PROP_FPS);
    cout << "After reopen, OpenCV reports FPS: " << actual_fps2 << endl;
    
    // Quick FPS test
    cout << "Quick 2-second test after reopen..." << endl;
    frame_count = 0;
    start_time = high_resolution_clock::now();
    end_time = start_time + seconds(2);
    
    while (high_resolution_clock::now() < end_time) {
        cap2 >> frame;
        if (!frame.empty()) {
            frame_count++;
        }
    }
    
    total_elapsed = duration<double>(high_resolution_clock::now() - start_time).count();
    average_fps = frame_count / total_elapsed;
    cout << "FPS after reopen: " << average_fps << endl;
    
    cap2.release();
    
    return 0;
}

