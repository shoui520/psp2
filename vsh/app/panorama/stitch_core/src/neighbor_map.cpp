#include "stitch_core_internal.h"

using namespace sce::Vectormath::Simd::Aos;

bool NeighborMap::IsNeighbor(const NeighborAttitude &a, const NeighborAttitude &b) {
	const float kDegToRad = 3.141592653589793f / 180.0f;
	Vector3 eulerA(-a.m_x, -a.m_y, a.m_z);
	Vector3 eulerB(-b.m_x, -b.m_y, b.m_z);

	Quat qA = Quat::rotation(eulerA * kDegToRad, kZXY);
	Matrix3 matA(qA);
	Vector3 viewA = matA * Vector3(0.0f, 0.0f, 1.0f);

	Quat qB = Quat::rotation(eulerB * kDegToRad, kZXY);
	Matrix3 matB(qB);
	Vector3 viewB = matB * Vector3(0.0f, 0.0f, 1.0f);

	static const float s_cosThreshold = (float)cos(50.0 * 3.141592653589793 / 180.0);
	return dot(viewA, viewB) >= s_cosThreshold;
}

int NeighborMap::AddPhoto(int id, const NeighborAttitude &att) {
	std::vector<int> neighbors;
	for (std::map<int, NeighborAttitude>::iterator it = m_attitudes.begin(); it != m_attitudes.end(); ++it) {
		if (it->first == id) {
			return -1;
		}
		if (IsNeighbor(att, it->second)) {
			neighbors.push_back(it->first);
			std::map<int, std::vector<int> >::iterator nit = m_neighbors.find(it->first);
			if (nit == m_neighbors.end()) {
				printf("NeighborMap::AddImage: image number not found.\n");
			} else {
				nit->second.push_back(id);
				std::sort(nit->second.begin(), nit->second.end());
			}
		}
	}
	m_neighbors.insert(std::make_pair(id, neighbors));
	m_attitudes.insert(std::make_pair(id, att));
	return 0;
}

int NeighborMap::RemovePhoto(int id) {
	std::map<int, NeighborAttitude>::iterator ait = m_attitudes.find(id);
	if (ait != m_attitudes.end()) {
		m_attitudes.erase(ait);
	}
	std::map<int, std::vector<int> >::iterator nit = m_neighbors.find(id);
	if (nit != m_neighbors.end()) {
		m_neighbors.erase(nit);
	}
	for (std::map<int, std::vector<int> >::iterator it = m_neighbors.begin(); it != m_neighbors.end(); ++it) {
		std::vector<int> &list = it->second;
		for (std::vector<int>::iterator lit = list.begin(); lit != list.end(); ++lit) {
			if (*lit == id) {
				list.erase(lit);
				break;
			}
		}
	}
	return 0;
}

int NeighborMap::HasNeighbor(int idA, int idB) {
	std::map<int, std::vector<int> >::iterator it = m_neighbors.find(idA);
	if (it == m_neighbors.end()) {
		return 0;
	}
	const std::vector<int> &list = it->second;
	for (size_t i = 0; i < list.size(); ++i) {
		if (list[i] == idB) {
			return 1;
		}
	}
	return 0;
}

void NeighborMap::Clear() {
	m_attitudes.clear();
	m_neighbors.clear();
}

int NeighborMap::GetNeighborCount(int id) {
	std::map<int, std::vector<int> >::iterator it = m_neighbors.find(id);
	if (it == m_neighbors.end()) {
		return -1;
	}
	return (int)it->second.size();
}
