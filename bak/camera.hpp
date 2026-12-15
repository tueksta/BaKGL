#pragma once

#include "bak/coordinates.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

float CalculateFieldOfView(float viewportHeight, float focalLength);

class Camera
{
public:
    Camera(
        glm::vec2 viewportDimensions,
        float fieldOfView,
        float moveSpeed,
        float turnSpeed);

    glm::mat4 CalculateOrthoMatrix(unsigned width, unsigned height);
    glm::mat4 CalculatePerspectiveMatrix(glm::vec2 viewportDimensions, float fieldOfView);
    void UseOrthoMatrix(unsigned width, unsigned height);
    void UsePerspectiveMatrix();
    // Shows more around the same view: the projection's x and y are scaled
    // by `scale` (< 1: wider), so the old view is the middle part of the
    // picture (drawing with a margin, see Graphics::PostProcess)
    void WidenView(glm::vec2 scale);

    void SetGameLocation(const BAK::GamePositionAndHeading& location);
    // Player preferences (step size / turn size), on top of SetSpeedScale
    void SetMoveFactor(float factor);
    void SetTurnFactor(float factor);
    void SetSpeedScale(float scale);
    float GetScaledMoveSpeed() const;
    BAK::GamePositionAndHeading GetGameLocation() const;
    glm::uvec2 GetGameTile() const;
    void SetPosition(const glm::vec3& position);
    void SetHeight(float height);
    void SetAngle(glm::vec2 angle);
    BAK::GameHeading GetHeading();
    double GetDeltaTime();
    void SetDeltaTime(double dt);

    void MoveForward();
    void MoveBackward();
    void StrafeForward();
    void StrafeBackward();
    void StrafeRight();
    void StrafeLeft();
    void StrafeUp();
    void StrafeDown();

    bool HasPendingMove() const;
    glm::vec3 GetPendingPosition() const;
    void SetPendingDelta(const glm::vec3& delta);
    void AcceptPendingMove();
    void RejectPendingMove();

    void PositionChanged();
    void UndoPositionChange();

    void RotateLeft();
    void RotateRight();
    void RotateVerticalUp();
    void RotateVerticalDown();

    glm::vec3 GetDirection() const;
    glm::vec3 GetForward() const;
    glm::vec3 GetRight() const;
    glm::vec3 GetUp() const;
    glm::vec2 GetAngle() const;
    BAK::GameHeading GetGameAngle() const;
    glm::mat4 GetViewMatrix() const;
    glm::vec3 GetPosition() const;
    glm::vec3 GetNormalisedPosition() const;
    const glm::mat4& GetProjectionMatrix() const;

    bool CheckAndResetDirty();
    unsigned GetAndClearUnitsTravelled();

    glm::vec2 GetViewportDimensions() const;
    void SetFieldOfView(float fieldOfView);
    // Player zoom on top of the zone's field of view (1 = original).
    // Re-applies the perspective unless the camera is in ortho mode.
    void SetFovZoom(float zoom);
    float GetFovZoom() const;

private:
    float mMoveSpeed;
    float mTurnSpeed;
    float mSpeedScale{1.0f};
    // From the player's step size and turn size preferences
    float mMoveFactor{1.0f};
    float mTurnFactor{1.0f};
    float mDeltaTime;

    float mOrthoZoom{1.0};
    float mFovZoom{1.0};
    bool mPerspective{false};
    glm::vec3 mPosition;
    glm::vec3 mLastPosition;
    glm::vec3 mPendingDelta{};
    double mDistanceTravelled;
    glm::mat4 mProjectionMatrix;
    glm::vec2 mAngle;

    glm::vec2 mViewportDimensions;
    float mFieldOfView;

    bool mDirty{};
};

