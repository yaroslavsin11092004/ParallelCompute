#pragma once
#include "re_pipeline.h"
#include <opencv2/opencv.hpp>
#include <opencv2/videoio.hpp>
struct VideoFrame {
	cv::Mat image;
	cv::Mat gray;
	long long id;
};

struct FaceData {
	cv::Mat image;
	cv::Mat gray;
	std::vector<cv::Rect> faces;
	long long id;
};

struct FinalResult {
	cv::Mat image;
	long long id;
};
inline void detect_with_pipeline() {
    cv::CascadeClassifier faceCascade("haarcascade_frontalface_default.xml");
    cv::CascadeClassifier eyeCascade("haarcascade_eye.xml");
    cv::CascadeClassifier smileCascade("haarcascade_smile.xml");
    std::mutex cascadeMutex;

    struct FaceObject {
        cv::Rect rect;
        std::vector<cv::Rect> eyes, smiles;
        int lastUpdateId = -1;
    };
    auto faceCache = std::make_shared<std::vector<FaceObject>>(2); 
    auto cacheMutex = std::make_shared<std::mutex>();

    auto pipe = RePipeline::create<VideoFrame>()
        .add_stage(ReFunctionWrapper<FaceData(VideoFrame)>([&](VideoFrame in) {
            FaceData out;
            out.image = in.image; out.gray = in.gray; out.id = in.id;
            cv::Mat small;
            cv::resize(in.gray, small, cv::Size(), 0.5, 0.5);
            
            std::vector<cv::Rect> found;
            {
                std::lock_guard<std::mutex> lock(cascadeMutex);
                faceCascade.detectMultiScale(small, found, 1.1, 5);
            }
            for (auto& r : found) {
                r.x *= 2; r.y *= 2; r.width *= 2; r.height *= 2;
                out.faces.push_back(r);
            }
            return out;
        }), 2, 5)
        .add_stage(ReFunctionWrapper<FinalResult(FaceData)>([&, faceCache, cacheMutex](FaceData in) {
            std::lock_guard<std::mutex> lock(*cacheMutex);
            
            for (const auto& found : in.faces) {
                int bestIdx = -1;
                double minDist = 150.0;
                for (int i = 0; i < (int)faceCache->size(); ++i) {
                    if ((*faceCache)[i].rect.area() > 0) {
                        cv::Point c1((*faceCache)[i].rect.x + (*faceCache)[i].rect.width/2, (*faceCache)[i].rect.y + (*faceCache)[i].rect.height/2);
                        cv::Point c2(found.x + found.width/2, found.y + found.height/2);
                        if (cv::norm(c1 - c2) < minDist) { bestIdx = i; }
                    }
                }
                
                int targetIdx = (bestIdx != -1) ? bestIdx : -1;
                if (targetIdx == -1) {
                    for(int i=0; i<faceCache->size(); ++i) if((*faceCache)[i].rect.area() == 0) { targetIdx = i; break; }
                }

                if (targetIdx != -1) {
                    auto& obj = (*faceCache)[targetIdx];
                    obj.rect = found; 

                    if (in.id % 2 == 0 || obj.eyes.empty()) {
                        cv::Mat roi = in.gray(obj.rect & cv::Rect(0,0,in.gray.cols,in.gray.rows));
                        if (!roi.empty()) {
                            std::lock_guard<std::mutex> lk(cascadeMutex);
                            cv::Rect eyeZone(0, 0, roi.cols, roi.rows * 0.55);
                            cv::Rect smileZone(0, roi.rows * 0.55, roi.cols, roi.rows * 0.45);
                            
                            eyeCascade.detectMultiScale(roi(eyeZone), obj.eyes, 1.15, 6);
                            smileCascade.detectMultiScale(roi(smileZone), obj.smiles, 1.15, 30);
                            for(auto& s : obj.smiles) s.y += smileZone.y;
                        }
                    }
                }
            }

            for (auto& obj : *faceCache) {
                if (obj.rect.area() > 0) {
                    cv::rectangle(in.image, obj.rect, {0, 255, 0}, 2);
                    for (auto& e : obj.eyes)
                        cv::circle(in.image, {obj.rect.x + e.x + e.width/2, obj.rect.y + e.y + e.height/2}, e.width/2, {255, 0, 0}, 2);
                    for (auto& s : obj.smiles)
                        cv::rectangle(in.image, {obj.rect.x + s.x, obj.rect.y + s.y, s.width, s.height}, {0, 255, 255}, 2);
                }
            }
            return FinalResult(in.image, in.id);
        }), 4, 10).build();

    pipe.run();
    cv::VideoCapture cap("ZUA (Lab6).mp4");
		auto lastTime = std::chrono::steady_clock::now();
    int frameCount = 0;
    int currentFps = 0;
    while(true) {
        cv::Mat raw; cap >> raw;
        if (raw.empty()) break;
        
        VideoFrame vf;
        vf.image = raw.clone();
        cv::cvtColor(vf.image, vf.gray, cv::COLOR_BGR2GRAY);
        cv::equalizeHist(vf.gray, vf.gray);
        static long long frameIdx = 0;
        vf.id = frameIdx++;
        
        pipe.push(std::move(vf));
        FinalResult res;
        if (pipe.get_result(res)) {
					frameCount++;
            auto currentTime = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(currentTime - lastTime).count();
            
            if (elapsed >= 1000) { 
                currentFps = frameCount;
                frameCount = 0;
                lastTime = currentTime;
            }

            std::string fpsText = "Pipeline FPS: " + std::to_string(currentFps);
            cv::putText(res.image, fpsText, {10, 30}, cv::FONT_HERSHEY_SIMPLEX, 0.8, {0, 255, 0}, 2);

            cv::imshow("Pipeline Video", res.image);
            if (cv::waitKey(1) == 27) break;
        }
    }
    pipe.stop();
}
