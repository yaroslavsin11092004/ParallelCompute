#include <opencv2/opencv.hpp>
#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <chrono>
#include "detect.h"
#include "video_buffers.h"



int main() {
    try {
    	//MultiFaceCacheDetector detector("ZUA (Lab6).mp4");
      //detector.start();
			detect_with_pipeline();
    } catch (const std::exception& e) { std::cerr << "Error: " << e.what() << std::endl; }
    return 0;
}
