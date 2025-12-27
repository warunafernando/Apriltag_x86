#include "apriltag_algorithm_factory.h"
#include "cpu_apriltag_algorithm.h"

#ifdef HAVE_CUDA_APRILTAG
#include "fast_apriltag_algorithm.h"
#endif

std::unique_ptr<AprilTagAlgorithm> AprilTagAlgorithmFactory::create(AlgorithmType type) {
    switch (type) {
        case CPU:
            return std::make_unique<CpuAprilTagAlgorithm>();
            
        case CUDA_GPU:
            // CUDA_GPU type not implemented yet, return CPU as fallback
            return std::make_unique<CpuAprilTagAlgorithm>();
            
        case FAST_APRILTAG:
#ifdef HAVE_CUDA_APRILTAG
            return std::make_unique<FastAprilTagAlgorithm>();
#else
            return nullptr;  // CUDA not available
#endif
            
        default:
            return nullptr;
    }
}

std::string AprilTagAlgorithmFactory::getName(AlgorithmType type) {
    switch (type) {
        case CPU:
            return "OpenCV CPU (AprilTag)";
        case CUDA_GPU:
            return "CUDA GPU (AprilTag)";
        case FAST_APRILTAG:
            return "Fast AprilTag";
        default:
            return "Unknown";
    }
}











