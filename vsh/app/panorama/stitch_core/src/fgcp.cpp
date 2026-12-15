#include "stitch_core_internal.h"

using namespace sce::Vectormath::Simd::Aos;

namespace {

static const float kPi = 3.14159265358979323846f;
static const float kDegToRad = kPi / 180.0f;
static const float kRadToDeg = 180.0f / kPi;
static const float kMinOverlapDeg = 7.5f;
static const float kRayLength = 800.0f;

} // namespace

FGCPLine::FGCPLine(const Vector3 &start, const Vector3 &end)
	: m_start(start), m_end(end), m_dir(0.0f, 0.0f, 0.0f), m_length(0.0f) {
	Vector3 diff = end - start;
	m_length = static_cast<float>(length(diff));
	if (m_length > 1e-6f) {
		m_dir = diff / m_length;
	}
}

FGCPPlane::FGCPPlane(const Vector3 &ptA, const Vector3 &ptB, const Vector3 &ptC)
	: m_origin(ptA), m_nx(0.0f), m_ny(0.0f), m_nz(0.0f), m_d(0.0f) {
	Vector3 edge1 = ptB - ptA;
	Vector3 edge2 = ptC - ptA;
	Vector3 n = normalize(cross(edge1, edge2));
	m_nx = static_cast<float>(n.getX());
	m_ny = static_cast<float>(n.getY());
	m_nz = static_cast<float>(n.getZ());
	m_d = static_cast<float>(dot(ptA, n));
}

__attribute__((noinline))
FGCP::FGCP()
	: m_fovDeg(0.0f),
	  m_imageSize(0.0f, 0.0f),
	  m_eulers(),
	  m_scale(0.0f),
	  m_corners(),
	  m_planes() {
}

void FGCP::SetParameters(
	float fovDeg,
	const Point2D &imageSize,
	const Vector3 &euler1,
	const Vector3 &euler2,
	float scale) {
	m_fovDeg = fovDeg;
	m_imageSize = imageSize;
	m_scale = scale;
	m_eulers.clear();

	Vector3 rad1 = euler1 * kDegToRad;
	m_eulers.push_back(rad1);
	m_eulers[0].setX(-m_eulers[0].getX());
	m_eulers[0].setY(-m_eulers[0].getY());

	Vector3 rad2 = euler2 * kDegToRad;
	m_eulers.push_back(rad2);
	m_eulers[1].setX(-m_eulers[1].getX());
	m_eulers[1].setY(-m_eulers[1].getY());
}

FGCP::~FGCP() {
}

bool FGCP::GenerateRays(
	const Vector3 &euler1,
	const Vector3 &euler2,
	std::vector<Vector3> *outRays) {
	if (outRays == NULL) {
		return false;
	}
	outRays->clear();

	Quat rot1 = Quat::rotation(euler1, kZXY);
	Quat rot2 = Quat::rotation(euler2, kZXY);
	Vector3 zAxis(0.0f, 0.0f, 1.0f);
	Vector3 dir1 = Matrix3(rot1) * zAxis;
	Vector3 dir2 = Matrix3(rot2) * zAxis;

	float cosAngle = static_cast<float>(dot(dir1, dir2));
	if (cosAngle > 1.0f) {
		cosAngle = 1.0f;
	} else if (cosAngle < -1.0f) {
		cosAngle = -1.0f;
	}
	float sepRad = acosf(cosAngle);
	float fovRad = m_fovDeg * kDegToRad;
	float overlapHalfRad = (fovRad - sepRad) * 0.5f;

	if (overlapHalfRad * kRadToDeg < kMinOverlapDeg) {
		return false;
	}

	Vector3 midDir = normalize(dir1 + dir2);
	Quat qMid = Quat::rotation(zAxis, midDir);
	Matrix3 midMat(qMid);

	Vector3 centerEnd = midMat * Vector3(0.0f, 0.0f, kRayLength);
	outRays->push_back(centerEnd);

	float pitchAngle = overlapHalfRad * m_scale;
	for (int i = 0; i < 8; ++i) {
		float rollAngle = static_cast<float>(i) * (45.0f * kDegToRad);
		Quat qRing = Quat::rotationZ(rollAngle) * Quat::rotationX(pitchAngle);
		Vector3 rayEnd = midMat * (Matrix3(qRing) * Vector3(0.0f, 0.0f, kRayLength));
		outRays->push_back(rayEnd);
	}

	return true;
}

Point2D FGCP::ProjectToImage(const Vector3 &point, const Vector3 &euler) {
	Quat rot = Quat::rotation(euler, kZXY);
	Matrix3 invRot = inverse(Matrix3(rot));
	Vector3 local = invRot * point;
	return Point2D(
		m_imageSize.x * 0.5f - static_cast<float>(local.getX()),
		m_imageSize.y * 0.5f - static_cast<float>(local.getY()));
}

bool FGCP::IntersectRays(
	const std::vector<Vector3> &rays,
	std::vector<FGCPPointPair> *outPairs) {
	if (outPairs == NULL || m_planes.size() < 2 || m_eulers.size() < 2) {
		return false;
	}
	outPairs->clear();
	Vector3 origin(0.0f, 0.0f, 0.0f);

	for (size_t i = 0; i < rays.size(); ++i) {
		FGCPLine ray(origin, rays[i]);
		Vector3 hitPts[2];
		bool valid = true;

		for (int p = 0; p < 2; ++p) {
			const FGCPPlane &plane = m_planes[static_cast<size_t>(p)];
			Vector3 normal(plane.m_nx, plane.m_ny, plane.m_nz);
			float denom = static_cast<float>(dot(normal, ray.m_dir));
			if (fabsf(denom) < 1e-6f) {
				valid = false;
				break;
			}
			float t = (plane.m_d - static_cast<float>(dot(normal, ray.m_start))) / denom;
			if (t <= 0.0f) {
				valid = false;
				break;
			}
			hitPts[p] = ray.m_start + ray.m_dir * t;
		}

		if (!valid) {
			continue;
		}

		Point2D pt1 = ProjectToImage(hitPts[0], m_eulers[0]);
		Point2D pt2 = ProjectToImage(hitPts[1], m_eulers[1]);
		if (pt1.x >= 0.0f && pt1.x <= m_imageSize.x &&
			pt1.y >= 0.0f && pt1.y <= m_imageSize.y &&
			pt2.x >= 0.0f && pt2.x <= m_imageSize.x &&
			pt2.y >= 0.0f && pt2.y <= m_imageSize.y) {
			outPairs->push_back(FGCPPointPair(pt1, pt2));
		}
	}

	return !outPairs->empty();
}

bool FGCP::Execute(std::vector<FGCPPointPair> *outPairs) {
	if (outPairs == NULL || m_eulers.size() < 2) {
		return false;
	}
	m_corners.clear();
	m_planes.clear();

	const float halfW = m_imageSize.x * 0.5f;
	const float halfH = m_imageSize.y * 0.5f;
	const float focal = halfW / tanf((m_fovDeg * 0.5f) * kDegToRad);

	m_corners.push_back(Vector3(-halfW, -halfH, focal));
	m_corners.push_back(Vector3(halfW, -halfH, focal));
	m_corners.push_back(Vector3(halfW, halfH, focal));
	m_corners.push_back(Vector3(-halfW, halfH, focal));

	for (size_t i = 0; i < m_eulers.size(); ++i) {
		Quat rot = Quat::rotation(m_eulers[i], kZXY);
		Matrix3 rotMat(rot);
		Vector3 cornerTL = rotMat * m_corners[0];
		Vector3 cornerTR = rotMat * m_corners[1];
		Vector3 cornerBR = rotMat * m_corners[2];
		m_planes.push_back(FGCPPlane(cornerTL, cornerTR, cornerBR));
	}

	std::vector<Vector3> rays;
	if (!GenerateRays(m_eulers[0], m_eulers[1], &rays)) {
		return false;
	}
	return IntersectRays(rays, outPairs);
}
