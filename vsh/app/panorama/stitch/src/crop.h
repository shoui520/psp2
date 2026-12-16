#ifndef STITCH_CROP_H
#define STITCH_CROP_H

#include <opencv2/core/core.hpp>

class ImageCrop {
public:
	cv::Mat m_origMask;
	cv::Mat m_workMask;
	cv::Rect m_coarseRect;
	int m_top;
	int m_topReserved;
	int m_bottom;
	int m_bottomReserved;
	int m_left;
	int m_leftReserved;
	int m_right;
	int m_rightReserved;

	explicit ImageCrop(const cv::Mat &mask);
	~ImageCrop();

	bool checkRect(const cv::Point &pt, const cv::Size &sz);
	cv::Rect searchMaxRect(cv::Point pt);
	void createGridMask();
	void fillInnerHoles();
	void execute(int priority);
};

#endif /* STITCH_CROP_H */
