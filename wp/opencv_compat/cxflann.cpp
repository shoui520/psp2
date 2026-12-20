/* Sony built OpenCV 2.1.0 without C++ exceptions; flann.hpp's unused load() throw is disabled. */
#include "_cxcore.h"
#define throw (void)
#include "../../../contrib/opencv-2.1.0/src/cxcore/cxflann.cpp"

namespace flann {
int wpFlannHierarchicalClusteringWithIndices(
	const Matrix<float> &features,
	Matrix<float> &centers,
	Matrix<int> &indices,
	const KMeansIndexParams &params);
}

namespace cv {
namespace flann {

/* 0x81118220: Sony 4-arg hierarchicalClustering overload */
int hierarchicalClustering(
	const Mat &features,
	Mat &centers,
	Mat &indices,
	const KMeansIndexParams &params)
{
	CV_Assert(features.type() == CV_32F);
	CV_Assert(features.isContinuous());
	::flann::Matrix<float> m_features(features.rows, features.cols, (float *)features.ptr<float>(0));

	CV_Assert(centers.type() == CV_32F);
	CV_Assert(centers.isContinuous());
	::flann::Matrix<float> m_centers(centers.rows, centers.cols, (float *)centers.ptr<float>(0));

	CV_Assert(indices.type() == CV_32S);
	CV_Assert(indices.isContinuous());
	::flann::Matrix<int> m_indices(indices.rows, indices.cols, (int *)indices.ptr<int>(0));

	return ::flann::wpFlannHierarchicalClusteringWithIndices(
		m_features,
		m_centers,
		m_indices,
		::flann::KMeansIndexParams(
			params.branching,
			params.iterations,
			(::flann_centers_init_t)params.centers_init,
			params.cb_index));
}

}
}
