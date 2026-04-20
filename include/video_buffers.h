#include <opencv2/opencv.hpp>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <chrono>
class MultiFaceCacheDetector {
private:
	struct FaceObject {
  	cv::Rect rect;
    std::vector<cv::Rect> eyes, smiles;
    bool active = false;
    int lostFrames = 0;
  };

  struct FrameData {
  	cv::Mat frame;
  	std::vector<FaceObject> objects;
    bool ready = false;
  };

  static const int BUFFER_SIZE = 4;
  FrameData buffers[BUFFER_SIZE];
  std::vector<FaceObject> faceCache;
  std::mutex syncMtx;
  std::condition_variable cv;
  std::atomic<bool> running{true};
  std::string videoPath;

  const double SMOOTH_ALPHA = 0.6;
  cv::Rect smoothRect(cv::Rect oldR, cv::Rect newR) {
  	if (oldR.area() == 0) return newR;
    	return cv::Rect(
      	oldR.x + (newR.x - oldR.x) * SMOOTH_ALPHA,
        oldR.y + (newR.y - oldR.y) * SMOOTH_ALPHA,
        oldR.width + (newR.width - oldR.width) * SMOOTH_ALPHA,
      	oldR.height + (newR.height - oldR.height) * SMOOTH_ALPHA
      );
    }

public:
	MultiFaceCacheDetector(const std::string& path) : videoPath(path) {
  	faceCache.resize(2);
  }

  void start() {
  	std::thread detectionThread(&MultiFaceCacheDetector::detectionLoop, this);
    renderLoop();
    	if (detectionThread.joinable()) detectionThread.join();
  }

private:
	void detectionLoop() {
  	cv::VideoCapture cap(videoPath);
    cv::CascadeClassifier faceCascade("haarcascade_frontalface_default.xml");
    cv::CascadeClassifier eyeCascade("haarcascade_eye.xml");
    cv::CascadeClassifier smileCascade("haarcascade_smile.xml");

    int currentWrite = 0;
    long long frameCounter = 0;

    while (running) {
      FrameData& buf = buffers[currentWrite];
      {
        std::unique_lock<std::mutex> lock(syncMtx);
        cv.wait(lock, [this, &buf] { return !buf.ready || !running; });
      }
    	if (!running) break;
    	cap >> buf.frame;
      if (buf.frame.empty()) { running = false; cv.notify_all(); break; }

      cv::Mat gray;
      cv::cvtColor(buf.frame, gray, cv::COLOR_BGR2GRAY);
    	cv::equalizeHist(gray, gray);

      std::vector<cv::Rect> foundFaces;
      faceCascade.detectMultiScale(gray, foundFaces, 1.1, 5, 0, cv::Size(80, 80));

      for (auto& cached : faceCache) cached.active = false;

      for (const auto& found : foundFaces) {
      	int bestIdx = -1;
        double minDist = 150.0;

        for (int i = 0; i < (int)faceCache.size(); ++i) {
        	if (faceCache[i].rect.area() > 0) {
          	cv::Point c1(faceCache[i].rect.x + faceCache[i].rect.width/2, faceCache[i].rect.y + faceCache[i].rect.height/2);
            cv::Point c2(found.x + found.width/2, found.y + found.height/2);
        		double d = cv::norm(c1 - c2);
          	if (d < minDist) { minDist = d; bestIdx = i; }
        	}
        }

        int targetIdx = (bestIdx != -1) ? bestIdx : -1;
      	if (targetIdx == -1) {
        for(int i=0; i < (int)faceCache.size(); ++i) 
          if (faceCache[i].rect.area() == 0) { targetIdx = i; break; }
        }

        if (targetIdx != -1) {
        	auto& obj = faceCache[targetIdx];
          obj.rect = smoothRect(obj.rect, found);
          obj.active = true;
          obj.lostFrames = 0;

        if (frameCounter % 2 == 0 || obj.eyes.empty()) {
          cv::Mat faceROI = gray(obj.rect & cv::Rect(0, 0, gray.cols, gray.rows));
          if (!faceROI.empty()) {
            cv::Rect eyeRegion(0, 0, faceROI.cols, faceROI.rows * 0.55);
            std::vector<cv::Rect> foundEyes;
            eyeCascade.detectMultiScale(faceROI(eyeRegion), foundEyes, 1.15, 6, 0, cv::Size(20, 20));
            obj.eyes = foundEyes;

            cv::Rect smileRegion(0, faceROI.rows * 0.55, faceROI.cols, faceROI.rows * 0.45);
          	std::vector<cv::Rect> foundSmiles;
            smileCascade.detectMultiScale(faceROI(smileRegion), foundSmiles, 1.15, 30, 0, cv::Size(30, 20));
                            
            for(auto& s : foundSmiles) s.y += smileRegion.y;
              obj.smiles = foundSmiles;
         	 }
        	}
      	}
    	}

    	for (auto& cached : faceCache) {
      	if (!cached.active) {
          cached.lostFrames++;
          if (cached.lostFrames > 15) cached.rect = cv::Rect(0,0,0,0);
        }
      }

      buf.objects = faceCache;
    	{
        std::lock_guard<std::mutex> lock(syncMtx);
        buf.ready = true;
      }
      cv.notify_all();
      frameCounter++;
      currentWrite = (currentWrite + 1) % BUFFER_SIZE;
      }
  }

	void renderLoop() {
  	int nextToRead = 0;
    auto lastTime = std::chrono::steady_clock::now();
    int frames = 0;
    double currentFps = 0;

    while (running) {
    	{
      	std::unique_lock<std::mutex> lock(syncMtx);
        cv.wait(lock, [this, nextToRead] { return buffers[nextToRead].ready || !running; });
    	}
      if (!running) break;

      FrameData& buf = buffers[nextToRead];
    	frames++;
      auto currentTime = std::chrono::steady_clock::now();
      auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(currentTime - lastTime).count();
      if (elapsed >= 1000) {
        currentFps = frames * 1000.0 / elapsed;
        frames = 0;
        lastTime = currentTime;
      }

      for (const auto& obj : buf.objects) {
      	if (obj.rect.area() > 0) {
          cv::rectangle(buf.frame, obj.rect, cv::Scalar(0, 255, 0), 2);
          for (const auto& e : obj.eyes)
            cv::circle(buf.frame, {obj.rect.x + e.x + e.width/2, obj.rect.y + e.y + e.height/2}, e.width/2, {255, 0, 0}, 2);
            for (const auto& s : obj.smiles)
               cv::rectangle(buf.frame, {obj.rect.x + s.x, obj.rect.y + s.y, s.width, s.height}, {0, 255, 255}, 2);
          }
    	}

      cv::putText(buf.frame, "FPS: " + std::to_string((int)currentFps), cv::Point(10, 30), 
      	cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(0, 255, 0), 2);

      cv::imshow("Stable Multi-Face Tracking", buf.frame);
      {
        std::lock_guard<std::mutex> lock(syncMtx);
        buf.ready = false; 
      }
      cv.notify_all();
      nextToRead = (nextToRead + 1) % BUFFER_SIZE;
      if (cv::waitKey(1) == 27) { running = false; cv.notify_all(); break; }
    }
  }
};
