#include "crop.h"

#include <stdio.h>
#include <opencv2/imgproc/imgproc.hpp>

static inline int countHorizontalRun(const cv::Mat &mask, cv::Point pt, int limit)
{
	int count = 0;
	int x = pt.x;
	const uchar *row = mask.data + mask.step[0] * pt.y + x;
	while (x < mask.cols) {
		if (*row == 0)
			break;
		++count;
		if (limit != 0 && count == limit)
			break;
		++x;
		++row;
	}
	return count;
}

static inline int countVerticalRun(const cv::Mat &mask, cv::Point pt, int limit)
{
	int count = 0;
	int y = pt.y;
	size_t step = mask.step[0];
	const uchar *ptr = mask.data + step * y + pt.x;
	while (y < mask.rows) {
		if (*ptr == 0)
			break;
		++count;
		if (limit != 0 && count == limit)
			break;
		++y;
		ptr += step;
	}
	return count;
}

ImageCrop::ImageCrop(const cv::Mat &mask)
	: m_origMask(),
	  m_workMask(),
	  m_coarseRect(0, 0, 0, 0),
	  m_top(0),
	  m_topReserved(0),
	  m_bottom(0),
	  m_bottomReserved(0),
	  m_left(0),
	  m_leftReserved(0),
	  m_right(0),
	  m_rightReserved(0)
{
	mask.copyTo(m_origMask);
}

ImageCrop::~ImageCrop()
{
}

bool ImageCrop::checkRect(const cv::Point &pt, const cv::Size &sz)
{
	bool ok = true;
	int x = pt.x;
	for (int i = 0; i < sz.width; ++i, ++x) {
		cv::Point cur(x, pt.y);
		if (countVerticalRun(m_workMask, cur, sz.height) < sz.height) {
			ok = false;
			break;
		}
	}
	return ok;
}

cv::Rect ImageCrop::searchMaxRect(cv::Point pt)
{
	cv::Rect best(pt.x, pt.y, 0, 0);
	int bestW = 0;
	int bestH = 0;
	if (m_workMask.data[m_workMask.step[0] * pt.y + pt.x] != 0) {
		int maxW = countHorizontalRun(m_workMask, pt, 0);
		int maxH = countVerticalRun(m_workMask, pt, 0);
		for (int w = 1; w <= maxW; ++w) {
			for (int h = 1; h <= maxH; ++h) {
				cv::Size sz(w, h);
				if (checkRect(pt, sz) && sz.width * sz.height > bestW * bestH) {
					bestW = sz.width;
					bestH = sz.height;
				}
			}
		}
	}
	best.width = bestW;
	best.height = bestH;
	return best;
}

void ImageCrop::createGridMask()
{
	int gridRows = m_origMask.rows / 40;
	int gridCols = m_origMask.cols / 40;
	if (m_origMask.cols % 40 != 0)
		++gridCols;
	if (m_origMask.rows % 40 != 0)
		++gridRows;
	m_workMask.create(gridRows, gridCols, CV_8UC1);
	for (int gx = 0; gx < gridCols; ++gx) {
		for (int gy = 0; gy < gridRows; ++gy) {
			uchar val = 255;
			for (int dx = 0; dx < 40 && gx * 40 + dx < m_origMask.cols; ++dx) {
				for (int dy = 0; dy < 40 && gy * 40 + dy < m_origMask.rows; ++dy) {
					if (m_origMask.data[m_origMask.step[0] * (gy * 40 + dy) + (gx * 40 + dx)] == 0) {
						val = 0;
						break;
					}
				}
				if (val == 0)
					break;
			}
			m_workMask.data[m_workMask.step[0] * gy + gx] = val;
		}
	}
}

void ImageCrop::fillInnerHoles()
{
	cv::Mat tmp;
	m_origMask.copyTo(tmp);

	for (int x = 0; x < tmp.cols; ++x) {
		if (tmp.data[x] == 0) {
			cv::floodFill(tmp, cv::Point(x, 0), cv::Scalar(128.0), 0, cv::Scalar(1.0), cv::Scalar(1.0), 4);
		}
	}
	for (int y = 0; y < tmp.rows; ++y) {
		if (tmp.data[tmp.step[0] * y + (tmp.cols - 1)] == 0) {
			cv::floodFill(tmp, cv::Point(tmp.cols - 1, y), cv::Scalar(128.0), 0, cv::Scalar(1.0), cv::Scalar(1.0), 4);
		}
	}
	for (int x = 0; x < tmp.cols; ++x) {
		if (tmp.data[tmp.step[0] * (tmp.rows - 1) + x] == 0) {
			cv::floodFill(tmp, cv::Point(x, tmp.rows - 1), cv::Scalar(128.0), 0, cv::Scalar(1.0), cv::Scalar(1.0), 4);
		}
	}
	for (int y = 0; y < tmp.rows; ++y) {
		if (tmp.data[tmp.step[0] * y] == 0) {
			cv::floodFill(tmp, cv::Point(0, y), cv::Scalar(128.0), 0, cv::Scalar(1.0), cv::Scalar(1.0), 4);
		}
	}
	for (int i = 0; i < tmp.cols * tmp.rows; ++i) {
		if (tmp.data[i] == 0) {
			m_origMask.data[i] = 255;
		}
	}
}

void ImageCrop::execute(int priority)
{
	fillInnerHoles();
	createGridMask();

	m_coarseRect = cv::Rect(0, 0, 0, 0);
	for (int x = 0; x < m_workMask.cols; ++x) {
		for (int y = 0; y < m_workMask.rows; ++y) {
			cv::Rect r = searchMaxRect(cv::Point(x, y));
			bool better = false;
			bool equal = false;
			if (priority == 2) {
				better = r.width > m_coarseRect.width;
				equal = r.width == m_coarseRect.width;
			} else if (priority == 3) {
				better = r.height > m_coarseRect.height;
				equal = r.height == m_coarseRect.height;
			} else {
				equal = true;
			}
			if (better) {
				m_coarseRect = r;
			} else if (equal) {
				if (r.width * r.height > m_coarseRect.width * m_coarseRect.height) {
					m_coarseRect = r;
				}
			}
		}
	}

	m_coarseRect.x *= 40;
	m_coarseRect.y *= 40;
	m_coarseRect.width *= 40;
	m_coarseRect.height *= 40;
	if (m_coarseRect.width == 0) {
		m_coarseRect.x = 0;
		m_coarseRect.width = m_origMask.cols;
	}
	if (m_coarseRect.height == 0) {
		m_coarseRect.y = 0;
		m_coarseRect.height = m_origMask.rows;
	}

	m_workMask = m_origMask;

	m_top = m_coarseRect.y > 0 ? m_coarseRect.y : 0;
	m_left = m_coarseRect.x > 0 ? m_coarseRect.x : 0;
	m_bottom = m_coarseRect.y + m_coarseRect.height - 1;
	if (m_bottom > m_workMask.rows - 1)
		m_bottom = m_workMask.rows - 1;
	m_right = m_coarseRect.x + m_coarseRect.width - 1;
	if (m_right > m_workMask.cols - 1)
		m_right = m_workMask.cols - 1;

	int height = m_bottom - m_top + 1;
	int lx = m_left - 1;
	while (lx >= 0 && countVerticalRun(m_workMask, cv::Point(lx, m_top), height) == height)
		--lx;
	m_left = lx + 1;

	int rx = m_right + 1;
	while (rx < m_workMask.cols && countVerticalRun(m_workMask, cv::Point(rx, m_top), height) == height)
		++rx;
	m_right = rx - 1;

	int width = m_right - m_left + 1;
	int ty = m_top - 1;
	while (ty >= 0 && countHorizontalRun(m_workMask, cv::Point(m_left, ty), width) == width)
		--ty;
	m_top = ty + 1;

	for (;;) {
		int y = m_top - 1;
		int w = m_right - m_left;
		while (y >= 0 && countHorizontalRun(m_workMask, cv::Point(m_left + 1, y), w) == w)
			--y;
		if (m_top - 1 <= y + 1)
			break;
		m_top = y + 1;
		m_left += 1;
		printf("loop adjust corner top.\n");
	}

	for (;;) {
		int y = m_top - 1;
		int w = m_right - m_left;
		while (y >= 0 && countHorizontalRun(m_workMask, cv::Point(m_left, y), w) == w)
			--y;
		if (m_top - 1 <= y + 1)
			break;
		m_top = y + 1;
		m_right -= 1;
		printf("loop adjust corner top.\n");
	}

	for (;;) {
		int y = m_top - 1;
		int w = m_right - m_left - 1;
		while (y >= 0 && countHorizontalRun(m_workMask, cv::Point(m_left + 1, y), w) == w)
			--y;
		if (m_top - 2 <= y + 1)
			break;
		m_top = y + 1;
		m_left += 1;
		m_right -= 1;
		printf("loop adjust corner top.\n");
	}

	int by = m_bottom + 1;
	width = m_right - m_left + 1;
	while (by < m_workMask.rows && countHorizontalRun(m_workMask, cv::Point(m_left, by), width) == width)
		++by;
	m_bottom = by - 1;

	for (;;) {
		int y = m_bottom + 1;
		int w = m_right - m_left;
		while (y < m_workMask.rows && countHorizontalRun(m_workMask, cv::Point(m_left + 1, y), w) == w)
			++y;
		if (m_bottom + 1 >= y - 1)
			break;
		m_bottom = y - 1;
		m_left += 1;
		printf("loop adjust corner bottom.\n");
	}

	for (;;) {
		int y = m_bottom + 1;
		int w = m_right - m_left;
		while (y < m_workMask.rows && countHorizontalRun(m_workMask, cv::Point(m_left, y), w) == w)
			++y;
		if (m_bottom + 1 >= y - 1)
			break;
		m_bottom = y - 1;
		m_right -= 1;
		printf("loop adjust corner bottom.\n");
	}

	for (;;) {
		int y = m_bottom + 1;
		int w = m_right - m_left - 1;
		while (y < m_workMask.rows && countHorizontalRun(m_workMask, cv::Point(m_left + 1, y), w) == w)
			++y;
		if (m_bottom + 2 >= y - 1)
			break;
		m_bottom = y - 1;
		m_left += 1;
		m_right -= 1;
		printf("loop adjust corner bottom.\n");
	}
}
