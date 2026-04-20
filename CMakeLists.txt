cmake_minimum_required(VERSION 4.0)
project(ParCalc LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(OpenCV REQUIRED core imgproc highgui videoio)
add_executable(exe 
	./source/main.cc
	./source/producer.cc
	./source/lab3.cc
)

target_include_directories(exe PRIVATE
	./include 
	${OpenCV_INCLUDE_DIRS}
	~/SourceCode/c++/RippleOfMathReverie/include
)
target_link_libraries(exe
	${OpenCV_LIBS}
	 opencv_core
    opencv_imgcodecs
		 opencv_objdetect
    opencv_highgui
    opencv_imgproc
     opencv_videoio)
