#pragma once

#include <DirectXMath.h>

class Camera
{
public:
    void SetLens(float fovY, float aspect, float nearZ, float farZ);

    void SetPosition(const DirectX::XMFLOAT3& position) { m_position = position; }
    const DirectX::XMFLOAT3& Position() const { return m_position; }

    void Rotate(float yawDelta, float pitchDelta);

    void Move(float forward, float strafe, float updown);

    DirectX::XMMATRIX View() const;
    DirectX::XMMATRIX Proj() const { return DirectX::XMLoadFloat4x4(&m_proj); }
    DirectX::XMMATRIX ViewProj() const { return View() * Proj(); }

private:
    DirectX::XMFLOAT3 m_position{ 0.0f, 2.0f, -8.0f };
    float m_yaw = 0.0f;
    float m_pitch = 0.0f;

    DirectX::XMFLOAT4X4 m_proj{};
};
