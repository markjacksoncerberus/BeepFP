#pragma once
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace bfp {

constexpr float PI = 3.14159265358979323846f;
constexpr float DEG2RAD = PI / 180.0f;
constexpr float RAD2DEG = 180.0f / PI;

// Layout-identical to Ogre::Vector3 (3 floats, 12 bytes)
struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;

    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }

    float Dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
    Vec3 Cross(const Vec3& o) const {
        return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x};
    }
    float LengthSq() const { return x * x + y * y + z * z; }
    float Length() const { return std::sqrt(LengthSq()); }
    Vec3 Normalized(float eps = 1e-6f) const {
        float l = Length();
        return (l > eps) ? (*this / l) : Vec3{0, 0, 0};
    }
    bool IsFinite() const {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
    }
};

// Layout-identical to Ogre::Quaternion (w, x, y, z — 16 bytes)
struct Quat {
    float w = 1.0f, x = 0.0f, y = 0.0f, z = 0.0f;

    Quat() = default;
    Quat(float w_, float x_, float y_, float z_) : w(w_), x(x_), y(y_), z(z_) {}

    static Quat FromAxisAngle(const Vec3& axis, float rad) {
        if (!axis.IsFinite() || !std::isfinite(rad) || axis.LengthSq() < 1e-8f) {
            return {};
        }
        Vec3 a = axis.Normalized();
        float h = rad * 0.5f;
        float s = std::sin(h);
        return {std::cos(h), a.x * s, a.y * s, a.z * s};
    }

    // Yaw around +Y, then Pitch around local +X (Ogre right-handed, forward = -Z)
    static Quat FromYawPitch(float yaw, float pitch) {
        Quat qy = FromAxisAngle({0, 1, 0}, yaw);
        Quat qp = FromAxisAngle({1, 0, 0}, pitch);
        return qy * qp;
    }

    Quat operator*(const Quat& r) const {
        return {
            w * r.w - x * r.x - y * r.y - z * r.z,
            w * r.x + x * r.w + y * r.z - z * r.y,
            w * r.y - x * r.z + y * r.w + z * r.x,
            w * r.z + x * r.y - y * r.x + z * r.w
        };
    }

    Quat Normalized() const {
        float l = std::sqrt(w * w + x * x + y * y + z * z);
        if (l < 1e-6f) return {};
        return {w / l, x / l, y / l, z / l};
    }

    Quat Inverse() const {
        float n2 = w * w + x * x + y * y + z * z;
        if (n2 < 1e-8f) return {};
        float inv = 1.0f / n2;
        return {w * inv, -x * inv, -y * inv, -z * inv};
    }

    // Shortest-arc rotation mapping unit vector `from` onto unit vector `to`
    static Quat FromToRotation(const Vec3& from, const Vec3& to) {
        if (!from.IsFinite() || !to.IsFinite() || from.LengthSq() < 1e-8f || to.LengthSq() < 1e-8f) {
            return {};
        }
        Vec3 f = from.Normalized();
        Vec3 t = to.Normalized();
        float d = std::clamp(f.Dot(t), -1.0f, 1.0f);
        if (d > 0.9999f) return {};
        if (d < -0.9999f) {
            Vec3 axis = Vec3{1, 0, 0}.Cross(f);
            if (axis.LengthSq() < 1e-4f) axis = Vec3{0, 1, 0}.Cross(f);
            return FromAxisAngle(axis.Normalized(), PI);
        }
        Vec3 c = f.Cross(t);
        float s = std::sqrt((1.0f + d) * 2.0f);
        float invs = 1.0f / s;
        return Quat{s * 0.5f, c.x * invs, c.y * invs, c.z * invs}.Normalized();
    }

    float Dot(const Quat& o) const {
        return w * o.w + x * o.x + y * o.y + z * o.z;
    }

    static Quat Slerp(const Quat& aIn, const Quat& bIn, float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        Quat a = aIn.Normalized();
        Quat b = bIn.Normalized();
        float dot = a.Dot(b);
        if (dot < 0.0f) {
            b = {-b.w, -b.x, -b.y, -b.z};
            dot = -dot;
        }
        dot = std::clamp(dot, 0.0f, 1.0f);
        if (dot > 0.9995f) {
            return Quat{
                a.w + (b.w - a.w) * t,
                a.x + (b.x - a.x) * t,
                a.y + (b.y - a.y) * t,
                a.z + (b.z - a.z) * t
            }.Normalized();
        }
        float theta = std::acos(dot);
        float sinTheta = std::sin(theta);
        float w0 = std::sin((1.0f - t) * theta) / sinTheta;
        float w1 = std::sin(t * theta) / sinTheta;
        return Quat{
            a.w * w0 + b.w * w1,
            a.x * w0 + b.x * w1,
            a.y * w0 + b.y * w1,
            a.z * w0 + b.z * w1
        }.Normalized();
    }

    // Construct a unit quaternion from an orthonormal right-handed 3x3 basis (columns xAxis, yAxis, zAxis)
    static Quat FromBasis(const Vec3& xAxis, const Vec3& yAxis, const Vec3& zAxis) {
        float m00 = xAxis.x, m01 = yAxis.x, m02 = zAxis.x;
        float m10 = xAxis.y, m11 = yAxis.y, m12 = zAxis.y;
        float m20 = xAxis.z, m21 = yAxis.z, m22 = zAxis.z;
        float trace = m00 + m11 + m22;
        Quat q{};
        if (trace > 0.0f) {
            float s = std::sqrt(trace + 1.0f) * 2.0f;
            q.w = 0.25f * s;
            q.x = (m21 - m12) / s;
            q.y = (m02 - m20) / s;
            q.z = (m10 - m01) / s;
        } else if (m00 > m11 && m00 > m22) {
            float s = std::sqrt(std::max(1e-8f, 1.0f + m00 - m11 - m22)) * 2.0f;
            q.w = (m21 - m12) / s;
            q.x = 0.25f * s;
            q.y = (m01 + m10) / s;
            q.z = (m02 + m20) / s;
        } else if (m11 > m22) {
            float s = std::sqrt(std::max(1e-8f, 1.0f + m11 - m00 - m22)) * 2.0f;
            q.w = (m02 - m20) / s;
            q.x = (m01 + m10) / s;
            q.y = 0.25f * s;
            q.z = (m12 + m21) / s;
        } else {
            float s = std::sqrt(std::max(1e-8f, 1.0f + m22 - m00 - m11)) * 2.0f;
            q.w = (m10 - m01) / s;
            q.x = (m02 + m20) / s;
            q.y = (m12 + m21) / s;
            q.z = 0.25f * s;
        }
        return q.Normalized();
    }

    static Quat FromEulerXYZ(const Vec3& e) {
        Quat qx = FromAxisAngle({1, 0, 0}, e.x);
        Quat qy = FromAxisAngle({0, 1, 0}, e.y);
        Quat qz = FromAxisAngle({0, 0, 1}, e.z);
        return (qz * qy * qx).Normalized();
    }

    Vec3 Rotate(const Vec3& v) const {
        Vec3 qv{x, y, z};
        Vec3 uv = qv.Cross(v);
        Vec3 uuv = qv.Cross(uv);
        return v + (uv * w + uuv) * 2.0f;
    }
};

// Layout-identical to Ogre::Matrix4 (row-major 4x4 floats)
struct Mat4 {
    float m[4][4] = {};

    Mat4 operator*(const Mat4& b) const {
        Mat4 out{};
        for (int r = 0; r < 4; ++r) {
            for (int c = 0; c < 4; ++c) {
                float s = 0.0f;
                for (int k = 0; k < 4; ++k) s += m[r][k] * b.m[k][c];
                out.m[r][c] = s;
            }
        }
        return out;
    }

    // Ogre convention: clip = M * [x, y, z, 1]^T
    bool ProjectPoint(const Vec3& p, float screenW, float screenH, float& outX, float& outY, float* outDepth = nullptr) const {
        if (!p.IsFinite()) return false;
        float cx = m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + m[0][3];
        float cy = m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + m[1][3];
        float cz = m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z + m[2][3];
        float cw = m[3][0] * p.x + m[3][1] * p.y + m[3][2] * p.z + m[3][3];
        if (!std::isfinite(cw) || cw <= 0.10f) return false;
        float invW = 1.0f / cw;
        float ndcX = cx * invW;
        float ndcY = cy * invW;
        if (!std::isfinite(ndcX) || !std::isfinite(ndcY) || std::fabs(ndcX) > 8.0f || std::fabs(ndcY) > 8.0f) return false;
        if (outDepth) *outDepth = cz * invW;
        outX = (ndcX * 0.5f + 0.5f) * screenW;
        outY = (0.5f - ndcY * 0.5f) * screenH;
        return true;
    }
};

struct Capsule {
    Vec3 a;
    Vec3 b;
    float radius = 1.0f;
};

struct SegmentHit {
    bool hit = false;
    float distSq = 1e30f;
    float s = 0.0f; // param on seg1 [0,1]
    float t = 0.0f; // param on seg2 [0,1]
    Vec3 pointOnSeg1;
    Vec3 pointOnSeg2;
};

// Exact closest points between two 3D line segments P1->Q1 and P2->Q2 (Ericson RTCD)
inline SegmentHit ClosestPointsSegmentSegment(const Vec3& p1, const Vec3& q1, const Vec3& p2, const Vec3& q2) {
    Vec3 d1 = q1 - p1;
    Vec3 d2 = q2 - p2;
    Vec3 r  = p1 - p2;
    float a = d1.Dot(d1);
    float e = d2.Dot(d2);
    float f = d2.Dot(r);

    float s = 0.0f, t = 0.0f;
    constexpr float EPS = 1e-6f;

    if (a <= EPS && e <= EPS) {
        s = t = 0.0f;
    } else if (a <= EPS) {
        s = 0.0f;
        t = std::clamp(f / e, 0.0f, 1.0f);
    } else {
        float c = d1.Dot(r);
        if (e <= EPS) {
            t = 0.0f;
            s = std::clamp(-c / a, 0.0f, 1.0f);
        } else {
            float b = d1.Dot(d2);
            float denom = a * e - b * b;
            if (denom > EPS * a * e) {
                s = std::clamp((b * f - c * e) / denom, 0.0f, 1.0f);
            } else {
                s = 0.0f;
            }
            t = (b * s + f) / e;
            if (t < 0.0f) {
                t = 0.0f;
                s = std::clamp(-c / a, 0.0f, 1.0f);
            } else if (t > 1.0f) {
                t = 1.0f;
                s = std::clamp((b - c) / a, 0.0f, 1.0f);
            }
        }
    }

    Vec3 c1 = p1 + d1 * s;
    Vec3 c2 = p2 + d2 * t;
    Vec3 diff = c1 - c2;
    SegmentHit res;
    res.s = s;
    res.t = t;
    res.pointOnSeg1 = c1;
    res.pointOnSeg2 = c2;
    res.distSq = diff.LengthSq();
    return res;
}

// Continuous swept blade check: subdivides motion from (prevHilt->prevTip) to (currHilt->currTip)
// into N sub-steps so fast swings never tunnel through thin limbs (e.g. Hiver arms/legs).
struct SweptHitResult {
    bool hit = false;
    float sweepAlpha = 1.0f; // 0 = prev frame, 1 = curr frame
    float bladeU = 0.0f;     // 0 = hilt, 1 = tip
    Vec3 hitPoint;
    Vec3 swingVelocity;
};

inline SweptHitResult IntersectSweptBladeCapsule(
    const Vec3& prevHilt, const Vec3& prevTip,
    const Vec3& currHilt, const Vec3& currTip,
    float bladeRadius,
    const Capsule& limb,
    int substeps = 6)
{
    SweptHitResult best;
    if (!prevHilt.IsFinite() || !prevTip.IsFinite() || !currHilt.IsFinite() || !currTip.IsFinite() ||
        !limb.a.IsFinite() || !limb.b.IsFinite() ||
        !std::isfinite(bladeRadius) || !std::isfinite(limb.radius) || substeps < 0) {
        return best;
    }
    float rSum = bladeRadius + limb.radius;
    if (!std::isfinite(rSum) || rSum <= 0.0f) {
        return best;
    }
    float rSumSq = rSum * rSum;

    Vec3 prevVec = prevTip - prevHilt;
    Vec3 currVec = currTip - currHilt;
    float prevLen = prevVec.Length();
    float currLen = currVec.Length();
    bool canPreserveArc = (prevLen > 1e-3f && currLen > 1e-3f);
    Vec3 prevDir = canPreserveArc ? (prevVec / prevLen) : Vec3{};
    Vec3 currDir = canPreserveArc ? (currVec / currLen) : Vec3{};
    float cosTheta = canPreserveArc ? std::clamp(prevDir.Dot(currDir), -1.0f, 1.0f) : 1.0f;
    float theta = std::acos(cosTheta);
    float sinTheta = std::sin(theta);

    for (int i = 0; i <= substeps; ++i) {
        float alpha = (substeps > 0) ? (float(i) / float(substeps)) : 1.0f;
        Vec3 h = prevHilt + (currHilt - prevHilt) * alpha;
        Vec3 t;
        if (canPreserveArc) {
            // Preserve true rotational blade arc radius across fast wide swings (no chord shrinkage!)
            Vec3 dir;
            if (sinTheta > 1e-3f) {
                float w0 = std::sin((1.0f - alpha) * theta) / sinTheta;
                float w1 = std::sin(alpha * theta) / sinTheta;
                dir = (prevDir * w0 + currDir * w1).Normalized();
            } else {
                dir = (prevDir + (currDir - prevDir) * alpha).Normalized();
            }
            float len = prevLen + (currLen - prevLen) * alpha;
            t = h + dir * len;
        } else {
            t = prevTip + (currTip - prevTip) * alpha;
        }
        SegmentHit sh = ClosestPointsSegmentSegment(h, t, limb.a, limb.b);
        if (sh.distSq <= rSumSq) {
            best.hit = true;
            best.sweepAlpha = alpha;
            best.bladeU = sh.s;
            best.hitPoint = sh.pointOnSeg2;
            Vec3 prevPt = prevHilt + (prevTip - prevHilt) * sh.s;
            Vec3 currPt = currHilt + (currTip - currHilt) * sh.s;
            best.swingVelocity = currPt - prevPt;
            return best; // earliest hit along the sweep
        }
    }
    return best;
}

} // namespace bfp
