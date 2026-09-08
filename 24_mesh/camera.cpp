#include "camera.h"

#include <algorithm>
#include <cmath>

using namespace DirectX;

void Camera::SetLens(float fovY, float aspect, float nearZ, float farZ)
{
    XMStoreFloat4x4(&m_proj, XMMatrixPerspectiveFovLH(fovY, aspect, nearZ, farZ));
}

void Camera::Rotate(float yawDelta, float pitchDelta)
{
    m_yaw += yawDelta;
    m_pitch += pitchDelta;

    const float kLimit = XMConvertToRadians(89.0f);
    m_pitch = std::clamp(m_pitch, -kLimit, kLimit);
}

void Camera::Move(float forward, float strafe, float updown)
{
    const float sinYaw = std::sin(m_yaw);
    const float cosYaw = std::cos(m_yaw);

    m_position.x += forward * sinYaw + strafe * cosYaw;
    m_position.z += forward * cosYaw - strafe * sinYaw;
    m_position.y += updown;
}

XMMATRIX Camera::View() const
{
    const float cosPitch = std::cos(m_pitch);
    const XMVECTOR look = XMVectorSet(
        cosPitch * std::sin(m_yaw),
        std::sin(m_pitch),
        cosPitch * std::cos(m_yaw),
        0.0f);

    return XMMatrixLookToLH(
        XMLoadFloat3(&m_position), look, XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
}
