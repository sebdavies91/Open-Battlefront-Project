// Segment test for the zero-radius Ghoul2 collision path. Keep the plane
// intersection and edge-test order used by the original hit-location code.
#ifndef GHOUL2_RAY_H
#define GHOUL2_RAY_H

#include <cmath>

namespace Ghoul2Trace {
struct Vector {
	float x, y, z;
	explicit Vector(const float *v) : x(v[0]), y(v[1]), z(v[2]) {}
	Vector(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
	Vector operator-(const Vector &v) const { return Vector(x - v.x, y - v.y, z - v.z); }
	float dot(const Vector &v) const { return x * v.x + y * v.y + z * v.z; }
	Vector cross(const Vector &v) const {
		return Vector(y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x);
	}
	void store(float *out) const { out[0] = x; out[1] = y; out[2] = z; }
};

class Segment {
	Vector start, dir;
public:
	Segment(const float *from, const float *to) : start(from), dir(Vector(to) - start) {}
	bool hit(const float *a, const float *b, const float *c, bool backFaces, bool frontFaces,
		float *outPoint, float *outNormal, float *outFace) const {
		Vector va(a), vb(b), vc(c);
		Vector normal = (vb - va).cross(vc - va);
		float face = dir.dot(normal);
		normal.store(outNormal);
		*outFace = face;
		if (std::fabs(face) < 1E-10f || (!backFaces && face > 0) || (!frontFaces && face < 0))
			return false;
		float t = (va - start).dot(normal) / face;
		if (t < 0 || t > 1)
			return false;
		Vector point(dir.x * t + start.x, dir.y * t + start.y, dir.z * t + start.z);
		point.store(outPoint);
		Vector pa = va - point, pb = vb - point, pc = vc - point;
		if (pa.cross(pb).dot(normal) < 0 || pc.cross(pa).dot(normal) < 0 || pb.cross(pc).dot(normal) < 0)
			return false;
		return true;
	}
};
}
#endif
