#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include "Camera.h"
#include "Shader.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <deque>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <array>
#include <random>

constexpr float HalfWidth = 2.0f;
constexpr float CeilingHeight = 3.0f;
constexpr float NearZ = 0.0f;
constexpr float EyeHeight = 1.65f;
constexpr float WallMargin = 0.25f;
constexpr float HallHalfWidth = 4.0f;
constexpr float LowerFloorY = -0.5f;

const float FarZ = -24.0f;
const float HallBackZ = 8.0f;
const float TurnLeftX = -HalfWidth - 10.0f;
const float TurnFrontZ = FarZ + 4.0f;

const float JunctionLeftX = TurnLeftX - 4.0f;
const float JunctionFarZ = FarZ - 7.0f;
const float JunctionNearZ = TurnFrontZ + 7.0f;

const float SlopeEndZ = JunctionFarZ - 6.0f;
const float LandingEndZ = SlopeEndZ - 4.0f;
const float ClassroomCenterX = (JunctionLeftX + TurnLeftX) * 0.5f;

const float LowerHallMinX = ClassroomCenterX - 9.0f;
const float LowerHallMaxX = ClassroomCenterX + 9.0f;
const float ClassroomDoorZ = LandingEndZ - 4.0f;

const float ClassroomMinX = ClassroomCenterX - 4.0f;
const float ClassroomMaxX = ClassroomCenterX + 4.0f;
const float ClassroomBackZ = ClassroomDoorZ - 8.0f;
const float DoorMinX = ClassroomCenterX - 1.2f;
const float DoorMaxX = ClassroomCenterX + 1.2f;

constexpr float UpRampLength = 16.0f;
constexpr float UpRampRise = 3.3f;
constexpr float UpperFloorY = LowerFloorY + UpRampRise;
constexpr float UpperLandingLength = 4.0f;

const float LeftRampEndX = LowerHallMaxX + UpRampLength;
const float RightRampEndX = LowerHallMinX - UpRampLength;
const float LeftLandingEndX = LeftRampEndX + UpperLandingLength;
const float RightLandingEndX = RightRampEndX - UpperLandingLength;

const float RoofEdgeX = RightLandingEndX - 13.0f;
const float RoofFarZ = ClassroomDoorZ - 8.0f;
const float RoofNearZ = LandingEndZ + 8.0f;

const float UpperLinkFarZ = LandingEndZ + 4.0f;
const float UpperLinkNearZ = RoofNearZ - 0.5f;

const float TatamiRoomEndX = LeftLandingEndX + 7.0f;
const float TatamiRoomFarZ = ClassroomDoorZ - 2.0f;
const float TatamiRoomNearZ = LandingEndZ + 2.0f;
const float TatamiDoorCenterZ = (ClassroomDoorZ + LandingEndZ) * 0.5f;
const float TatamiDoorMinZ = TatamiDoorCenterZ - 1.0f;
const float TatamiDoorMaxZ = TatamiDoorCenterZ + 1.0f;

// The route choices are in the player's left/right frame at each junction.
struct RouteLayout {
    unsigned int id;

    bool entranceRight() const { return (id & 1u) != 0; }
    bool rampLeft() const { return (id & 2u) != 0; }
    bool tatamiRight() const { return (id & 4u) != 0; }
    bool useDetour() const { return entranceRight() != rampLeft(); }
    bool swapUpperDestinations() const { return entranceRight() != tatamiRight(); }
    float worldX(float x) const { return entranceRight() ? -x : x; }
};

struct SidePlacement {
    float originalEntrance;
    float entrance;
    float direction;

    float placeX(float x) const { return entrance + direction * (x - originalEntrance); }
    float originalX(float x) const { return originalEntrance + direction * (x - entrance); }
};

SidePlacement tatamiPlacement(const RouteLayout& routes)
{
    if (routes.swapUpperDestinations()) {
        return {LeftLandingEndX, RightLandingEndX, -1.0f};
    }
    return {LeftLandingEndX, LeftLandingEndX, 1.0f};
}

SidePlacement roofPlacement(const RouteLayout& routes)
{
    if (routes.swapUpperDestinations()) {
        return {RightLandingEndX, LeftLandingEndX, -1.0f};
    }
    return {RightLandingEndX, RightLandingEndX, 1.0f};
}

const float DetourOuterX = JunctionLeftX - 12.0f;
const float DetourInnerX = DetourOuterX + 4.0f;
const float DetourBendZ = JunctionNearZ + 4.0f;
const float DetourSlopeTopZ = JunctionNearZ - 4.0f;
const float DetourSlopeBottomZ = DetourSlopeTopZ - 6.0f;

bool inDetour(float x, float z)
{
    if (x < DetourOuterX + WallMargin || x > TurnLeftX - WallMargin ||
        z < LandingEndZ + WallMargin || z > DetourBendZ - WallMargin) {
        return false;
    }

    // Three overlapping strips connect the opposite branch to the original landing.
    return z >= JunctionNearZ + WallMargin ||
           x <= DetourInnerX - WallMargin ||
           z <= SlopeEndZ - WallMargin;
}

struct RoomFurniture {
    glm::vec3 low;
    glm::vec3 high;
    glm::vec3 color;
};

// 顺序为书桌、立式床头柜、榻榻米床架。
const std::array<RoomFurniture, 3> tatamiFurniture = { {
    {
        {TatamiRoomEndX - 0.70f, UpperFloorY,         TatamiRoomFarZ + 0.65f},
        {TatamiRoomEndX - 0.05f, UpperFloorY + 0.76f, TatamiRoomFarZ + 2.25f},
        {0.56f, 0.38f, 0.23f}
    },
    {
        {TatamiRoomEndX - 0.55f, UpperFloorY,         TatamiRoomFarZ + 2.25f},
        {TatamiRoomEndX - 0.05f, UpperFloorY + 1.05f, TatamiRoomFarZ + 2.80f},
        {0.46f, 0.30f, 0.19f}
    },
    {
        {TatamiRoomEndX - 2.25f, UpperFloorY,         TatamiRoomFarZ + 2.80f},
        {TatamiRoomEndX - 0.05f, UpperFloorY + 0.23f, TatamiRoomFarZ + 4.35f},
        {0.61f, 0.45f, 0.27f}
    }
} };

struct Vertex {
    glm::vec3 position;
    glm::vec3 color;
    float useObjectColor;
};

struct Player {
    Camera camera{ glm::vec3(0.0f, EyeHeight, -1.5f) };
    bool firstMouse = true;
    double lastX = 0.0;
    double lastY = 0.0;
};

struct TatamiLighting {
    float secondsInside = 0.0f;
    float strength = 1.0f;
    bool dogVisible = false;

    void update(bool inside, float deltaTime)
    {
        if (dogVisible) {
            return;
        }

        constexpr float breathPeriod = 4.0f;
        constexpr float breathDuration = 2.0f * breathPeriod;
        constexpr float stableDelay = 0.4f;
        secondsInside = inside ? secondsInside + deltaTime : 0.0f;

        const float phase = glm::radians(360.0f)
            * std::min(secondsInside, breathDuration) / breathPeriod;
        const float target = 0.56f + 0.44f * std::cos(phase);
        strength = glm::mix(strength, target, 1.0f - std::exp(-7.0f * deltaTime));

        if (secondsInside >= breathDuration + stableDelay) {
            strength = 1.0f;
            dogVisible = true;
        }
    }
};

using DeskPositions = std::array<glm::vec2, 6>;

DeskPositions makeDeskPositions()
{
    std::mt19937 random{ std::random_device{}() };
    std::array<glm::vec2, 8> candidates;

    // 每行左右各有一个位置，中间留过道。
    for (int row = 0; row < 4; ++row) {
        const float z = ClassroomDoorZ - 1.55f - row * 1.7f;
        candidates[row * 2] = glm::vec2(ClassroomCenterX - 2.15f, z);
        candidates[row * 2 + 1] = glm::vec2(ClassroomCenterX + 2.15f, z);
    }

    std::shuffle(candidates.begin(), candidates.end(), random);

    std::uniform_real_distribution<float> offsetX(-0.15f, 0.15f);
    std::uniform_real_distribution<float> offsetZ(-0.06f, 0.06f);

    DeskPositions desks;
    for (std::size_t i = 0; i < desks.size(); ++i) {
        desks[i] = candidates[i] + glm::vec2(offsetX(random), offsetZ(random));
    }

    return desks;
}

bool inUpperLink(float x, float z)
{
    const bool inRightArm =
        x >= RightLandingEndX + WallMargin &&
        x <= RightRampEndX - WallMargin;

    const bool inLeftArm =
        x >= LeftRampEndX + WallMargin &&
        x <= LeftLandingEndX - WallMargin;

    const bool inEitherArm = (inRightArm || inLeftArm) &&
        z >= LandingEndZ - WallMargin &&
        z <= UpperLinkNearZ - WallMargin;

    const bool inCrossHall =
        x >= RightLandingEndX + WallMargin &&
        x <= LeftLandingEndX - WallMargin &&
        z >= UpperLinkFarZ + WallMargin &&
        z <= UpperLinkNearZ - WallMargin;

    return inEitherArm || inCrossHall;
}

std::vector<Vertex> makeCorridor(const DeskPositions& desks, const RouteLayout& routes)
{
    std::vector<Vertex> vertices;

    auto addQuad = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d,
        glm::vec3 color, float useObjectColor = 0.0f) {
            vertices.insert(vertices.end(), {
                {a, color, useObjectColor},
                {b, color, useObjectColor},
                {c, color, useObjectColor},
                {a, color, useObjectColor},
                {c, color, useObjectColor},
                {d, color, useObjectColor}
                });
        };

    const float left = -HalfWidth;
    const float right = HalfWidth;
    const float top = CeilingHeight;

    // 地板和天花板。
    addQuad({ left, 0, NearZ }, { right, 0, NearZ },
        { right, 0, FarZ }, { left, 0, FarZ }, { 0.60f, 0.47f, 0.26f });
    addQuad({ left, top, NearZ }, { right, top, NearZ },
        { right, top, FarZ }, { left, top, FarZ }, { 0.91f, 0.82f, 0.62f });

    // 左墙和右墙。
    addQuad({ left, 0, NearZ }, { left, 0, TurnFrontZ },
        { left, top, TurnFrontZ }, { left, top, NearZ },
        { 0.84f, 0.72f, 0.44f });
    addQuad({ right, 0, NearZ }, { right, 0, FarZ },
        { right, top, FarZ }, { right, top, NearZ }, { 0.85f, 0.72f, 0.46f });

    // 出生点背后的墙，以及走廊尽头的墙。
    const float hallLeft = -HallHalfWidth;
    const float hallRight = HallHalfWidth;

    const glm::vec3 hallWall(0.84f, 0.72f, 0.44f);
    const glm::vec3 hallFloor(0.53f, 0.46f, 0.36f);
    const glm::vec3 hallCeiling(0.63f, 0.54f, 0.47f);

    // 原直走廊正前方的墙，左侧开口仍可转弯。
    addQuad({ left, 0, FarZ }, { right, 0, FarZ },
        { right, top, FarZ }, { left, top, FarZ }, hallWall);

    // 地板和天花板从走廊入口延伸到空厅后方。
    addQuad({ hallLeft, 0, NearZ }, { hallRight, 0, NearZ },
        { hallRight, 0, HallBackZ }, { hallLeft, 0, HallBackZ }, hallFloor);
    addQuad({ hallLeft, top, NearZ }, { hallRight, top, NearZ },
        { hallRight, top, HallBackZ }, { hallLeft, top, HallBackZ }, hallCeiling);

    // 空厅的左墙、右墙和后墙。
    addQuad({ hallLeft, 0, NearZ }, { hallLeft, 0, HallBackZ },
        { hallLeft, top, HallBackZ }, { hallLeft, top, NearZ }, hallWall);
    addQuad({ hallRight, 0, NearZ }, { hallRight, 0, HallBackZ },
        { hallRight, top, HallBackZ }, { hallRight, top, NearZ }, hallWall);
    addQuad({ hallLeft, 0, HallBackZ }, { hallRight, 0, HallBackZ },
        { hallRight, top, HallBackZ }, { hallLeft, top, HallBackZ }, hallWall);

    // 接口两侧补墙，中间留出整条走廊宽度的开口。
    addQuad({ hallLeft, 0, NearZ }, { left, 0, NearZ },
        { left, top, NearZ }, { hallLeft, top, NearZ }, hallWall);
    addQuad({ right, 0, NearZ }, { hallRight, 0, NearZ },
        { hallRight, top, NearZ }, { right, top, NearZ }, hallWall);

    // 向左延伸的走廊：地板和天花板。
    addQuad({ TurnLeftX, 0, TurnFrontZ }, { left, 0, TurnFrontZ },
        { left, 0, FarZ }, { TurnLeftX, 0, FarZ }, hallFloor);
    addQuad({ TurnLeftX, top, TurnFrontZ }, { left, top, TurnFrontZ },
        { left, top, FarZ }, { TurnLeftX, top, FarZ }, hallCeiling);

    // 新走廊的两侧墙。
    addQuad({ TurnLeftX, 0, TurnFrontZ }, { left, 0, TurnFrontZ },
        { left, top, TurnFrontZ }, { TurnLeftX, top, TurnFrontZ }, hallWall);
    addQuad({ TurnLeftX, 0, FarZ }, { left, 0, FarZ },
        { left, top, FarZ }, { TurnLeftX, top, FarZ }, hallWall);

    // T 字路口的地板和天花板。
    addQuad({ JunctionLeftX, 0, JunctionNearZ }, { TurnLeftX, 0, JunctionNearZ },
        { TurnLeftX, 0, JunctionFarZ }, { JunctionLeftX, 0, JunctionFarZ }, hallFloor);
    addQuad({ JunctionLeftX, top, JunctionNearZ }, { TurnLeftX, top, JunctionNearZ },
        { TurnLeftX, top, JunctionFarZ }, { JunctionLeftX, top, JunctionFarZ }, hallCeiling);

    // 对着入口的一整面墙。
    addQuad({ JunctionLeftX, 0, JunctionNearZ }, { JunctionLeftX, 0, JunctionFarZ },
        { JunctionLeftX, top, JunctionFarZ }, { JunctionLeftX, top, JunctionNearZ }, hallWall);

    // 入口两侧的墙，中间留出和原走廊相连的开口。
    addQuad({ TurnLeftX, 0, JunctionNearZ }, { TurnLeftX, 0, TurnFrontZ },
        { TurnLeftX, top, TurnFrontZ }, { TurnLeftX, top, JunctionNearZ }, hallWall);
    addQuad({ TurnLeftX, 0, FarZ }, { TurnLeftX, 0, JunctionFarZ },
        { TurnLeftX, top, JunctionFarZ }, { TurnLeftX, top, FarZ }, hallWall);

    auto addPassageFloor = [&](float minX, float maxX, float startZ, float endZ,
                               float startY, float endY) {
        addQuad({minX, startY, startZ}, {maxX, startY, startZ},
                {maxX, endY, endZ}, {minX, endY, endZ}, hallFloor);
        addQuad({minX, startY + top, startZ}, {maxX, startY + top, startZ},
                {maxX, endY + top, endZ}, {minX, endY + top, endZ}, hallCeiling);
    };

    auto addPassageSide = [&](float x, float startZ, float endZ, float startY, float endY) {
        addQuad({x, startY, startZ}, {x, endY, endZ},
                {x, endY + top, endZ}, {x, startY + top, startZ}, hallWall);
    };

    auto addPassageEnd = [&](float minX, float maxX, float z, float groundY) {
        addQuad({minX, groundY, z}, {maxX, groundY, z},
                {maxX, groundY + top, z}, {minX, groundY + top, z}, hallWall);
    };

    // The classroom landing is shared by both ways down.
    addPassageFloor(JunctionLeftX, TurnLeftX, SlopeEndZ, LandingEndZ, LowerFloorY, LowerFloorY);
    addPassageSide(TurnLeftX, SlopeEndZ, LandingEndZ, LowerFloorY, LowerFloorY);

    if (routes.useDetour()) {
        addPassageEnd(JunctionLeftX, TurnLeftX, JunctionFarZ, 0.0f);
        addPassageEnd(DetourInnerX, TurnLeftX, SlopeEndZ, LowerFloorY);

        addPassageFloor(DetourOuterX, TurnLeftX, DetourBendZ, JunctionNearZ, 0.0f, 0.0f);
        addPassageEnd(DetourOuterX, TurnLeftX, DetourBendZ, 0.0f);
        addPassageEnd(DetourInnerX, JunctionLeftX, JunctionNearZ, 0.0f);
        addPassageSide(TurnLeftX, DetourBendZ, JunctionNearZ, 0.0f, 0.0f);

        addPassageFloor(DetourOuterX, DetourInnerX, JunctionNearZ, DetourSlopeTopZ, 0.0f, 0.0f);
        addPassageFloor(DetourOuterX, DetourInnerX, DetourSlopeTopZ, DetourSlopeBottomZ, 0.0f, LowerFloorY);
        addPassageFloor(DetourOuterX, DetourInnerX, DetourSlopeBottomZ, SlopeEndZ, LowerFloorY, LowerFloorY);

        addPassageSide(DetourOuterX, DetourBendZ, DetourSlopeTopZ, 0.0f, 0.0f);
        addPassageSide(DetourOuterX, DetourSlopeTopZ, DetourSlopeBottomZ, 0.0f, LowerFloorY);
        addPassageSide(DetourOuterX, DetourSlopeBottomZ, LandingEndZ, LowerFloorY, LowerFloorY);
        addPassageSide(DetourInnerX, JunctionNearZ, DetourSlopeTopZ, 0.0f, 0.0f);
        addPassageSide(DetourInnerX, DetourSlopeTopZ, DetourSlopeBottomZ, 0.0f, LowerFloorY);
        addPassageSide(DetourInnerX, DetourSlopeBottomZ, SlopeEndZ, LowerFloorY, LowerFloorY);

        addPassageFloor(DetourOuterX, JunctionLeftX, SlopeEndZ, LandingEndZ, LowerFloorY, LowerFloorY);
        addPassageEnd(DetourOuterX, JunctionLeftX, LandingEndZ, LowerFloorY);
    } else {
        addPassageEnd(JunctionLeftX, TurnLeftX, JunctionNearZ, 0.0f);
        addPassageFloor(JunctionLeftX, TurnLeftX, JunctionFarZ, SlopeEndZ, 0.0f, LowerFloorY);
        addPassageSide(JunctionLeftX, JunctionFarZ, SlopeEndZ, 0.0f, LowerFloorY);
        addPassageSide(TurnLeftX, JunctionFarZ, SlopeEndZ, 0.0f, LowerFloorY);
        addPassageSide(JunctionLeftX, SlopeEndZ, LandingEndZ, LowerFloorY, LowerFloorY);
    }

    const float lowerCeilingY = LowerFloorY + top;

    // 给低处的一个区域铺地板和天花板。
    auto addLowerFloorAndCeiling = [&](float minX, float maxX, float nearZ, float farZ) {
        addQuad({ minX, LowerFloorY, nearZ }, { maxX, LowerFloorY, nearZ },
            { maxX, LowerFloorY, farZ }, { minX, LowerFloorY, farZ }, hallFloor);
        addQuad({ minX, lowerCeilingY, nearZ }, { maxX, lowerCeilingY, nearZ },
            { maxX, lowerCeilingY, farZ }, { minX, lowerCeilingY, farZ }, hallCeiling);
        };

    // 沿 x 方向拉一面墙，z 固定。
    auto addWallAcrossX = [&](float minX, float maxX, float z) {
        addQuad({ minX, LowerFloorY, z }, { maxX, LowerFloorY, z },
            { maxX, lowerCeilingY, z }, { minX, lowerCeilingY, z }, hallWall);
        };

    // 沿 z 方向拉一面墙，x 固定。
    auto addWallAcrossZ = [&](float x, float nearZ, float farZ) {
        addQuad({ x, LowerFloorY, nearZ }, { x, LowerFloorY, farZ },
            { x, lowerCeilingY, farZ }, { x, lowerCeilingY, nearZ }, hallWall);
        };

    // 教室外的横向走廊。
    addLowerFloorAndCeiling(LowerHallMinX, LowerHallMaxX, LandingEndZ, ClassroomDoorZ);
    // 沿 x 方向画一段通道。两端高度不同时是上坡。
    auto addUpperPassage = [&](float startX, float endX,
        float startY, float endY,
        bool openSide = false) {
            // 地板
            addQuad({ startX, startY, LandingEndZ }, { endX, endY, LandingEndZ },
                { endX, endY, ClassroomDoorZ }, { startX, startY, ClassroomDoorZ },
                hallFloor);

            // 吊顶
            addQuad({ startX, startY + top, LandingEndZ }, { endX, endY + top, LandingEndZ },
                { endX, endY + top, ClassroomDoorZ }, { startX, startY + top, ClassroomDoorZ },
                hallCeiling);

            // 通向上层内侧走廊的这一侧，可以按需留空。
            if (!openSide) {
                addQuad({ startX, startY, LandingEndZ }, { endX, endY, LandingEndZ },
                    { endX, endY + top, LandingEndZ }, { startX, startY + top, LandingEndZ },
                    hallWall);
            }

            // 另一侧的墙
            addQuad({ startX, startY, ClassroomDoorZ }, { endX, endY, ClassroomDoorZ },
                { endX, endY + top, ClassroomDoorZ }, { startX, startY + top, ClassroomDoorZ },
                hallWall);
        };

    addUpperPassage(LowerHallMaxX, LeftRampEndX, LowerFloorY, UpperFloorY);
    addUpperPassage(LeftRampEndX, LeftLandingEndX, UpperFloorY, UpperFloorY, true);

    addUpperPassage(LowerHallMinX, RightRampEndX, LowerFloorY, UpperFloorY);
    addUpperPassage(RightRampEndX, RightLandingEndX, UpperFloorY, UpperFloorY, true);


    // 靠缓坡的一侧分成两段墙，中间留出坡底入口。
    if (!routes.useDetour()) {
        addWallAcrossX(LowerHallMinX, JunctionLeftX, LandingEndZ);
    }
    addWallAcrossX(TurnLeftX, LowerHallMaxX, LandingEndZ);

    // 靠教室的一侧也分成两段墙，中间留出教室门洞。
    addWallAcrossX(LowerHallMinX, DoorMinX, ClassroomDoorZ);
    addWallAcrossX(DoorMaxX, LowerHallMaxX, ClassroomDoorZ);

    // 教室的地板、天花板和三面墙。
    addLowerFloorAndCeiling(ClassroomMinX, ClassroomMaxX, ClassroomDoorZ, ClassroomBackZ);
    addWallAcrossZ(ClassroomMinX, ClassroomDoorZ, ClassroomBackZ);
    addWallAcrossZ(ClassroomMaxX, ClassroomDoorZ, ClassroomBackZ);
    addWallAcrossX(ClassroomMinX, ClassroomMaxX, ClassroomBackZ);
    // 用六个长方形围出一个长方体。
    auto addBox = [&](glm::vec3 low, glm::vec3 high, glm::vec3 color) {
        const glm::vec3 a(low.x, low.y, low.z);
        const glm::vec3 b(high.x, low.y, low.z);
        const glm::vec3 c(high.x, low.y, high.z);
        const glm::vec3 d(low.x, low.y, high.z);
        const glm::vec3 e(low.x, high.y, low.z);
        const glm::vec3 f(high.x, high.y, low.z);
        const glm::vec3 g(high.x, high.y, high.z);
        const glm::vec3 h(low.x, high.y, high.z);

        addQuad(a, b, c, d, color, 1.0f);
        addQuad(e, f, g, h, color, 1.0f);
        addQuad(a, b, f, e, color, 1.0f);
        addQuad(d, c, g, h, color, 1.0f);
        addQuad(a, d, h, e, color, 1.0f);
        addQuad(b, c, g, f, color, 1.0f);
        };

    const glm::vec3 boardColor(0.16f, 0.37f, 0.28f);
    const glm::vec3 woodColor(0.60f, 0.42f, 0.24f);
    const glm::vec3 legColor(0.30f, 0.27f, 0.23f);
    const float floorY = LowerFloorY;

    // 黑板贴在教室最里面的墙上。
    addBox({ ClassroomCenterX - 2.0f, floorY + 1.10f, ClassroomBackZ + 0.01f },
        { ClassroomCenterX + 2.0f, floorY + 2.12f, ClassroomBackZ + 0.08f },
        boardColor);

    // 黑板前的讲台。
    addBox({ ClassroomCenterX - 0.85f, floorY,         ClassroomBackZ + 0.40f },
        { ClassroomCenterX + 0.85f, floorY + 0.90f, ClassroomBackZ + 1.05f },
        woodColor);

    auto addLegs = [&](float x, float z, float halfX, float halfZ, float height) {
        for (float sideX : {-1.0f, 1.0f}) {
            for (float sideZ : {-1.0f, 1.0f}) {
                const float legX = x + sideX * halfX;
                const float legZ = z + sideZ * halfZ;
                addBox({ legX - 0.025f, floorY,          legZ - 0.025f },
                    { legX + 0.025f, floorY + height, legZ + 0.025f },
                    legColor);
            }
        }
        };

    for (const glm::vec2& desk : desks) {
        const float x = desk.x;
        const float z = desk.y;

        // 课桌的桌板和四条腿。
        addBox({ x - 0.45f, floorY + 0.70f, z - 0.23f },
            { x + 0.45f, floorY + 0.76f, z + 0.23f }, woodColor);
        addLegs(x, z, 0.39f, 0.17f, 0.70f);

        // 椅子摆在桌子后面，朝向黑板。
        const float chairZ = z + 0.49f;
        addBox({ x - 0.21f, floorY + 0.42f, chairZ - 0.19f },
            { x + 0.21f, floorY + 0.48f, chairZ + 0.19f }, woodColor);
        addLegs(x, chairZ, 0.15f, 0.13f, 0.42f);

        addBox({ x - 0.21f, floorY + 0.48f, chairZ + 0.12f },
            { x + 0.21f, floorY + 0.86f, chairZ + 0.19f }, woodColor);
    }

    const std::size_t tatamiStart = vertices.size();
    const float roomCeilingY = UpperFloorY + top;

    // 房间的地板和天花板。
    addQuad({ LeftLandingEndX, UpperFloorY, TatamiRoomNearZ },
        { TatamiRoomEndX,   UpperFloorY, TatamiRoomNearZ },
        { TatamiRoomEndX,   UpperFloorY, TatamiRoomFarZ },
        { LeftLandingEndX, UpperFloorY, TatamiRoomFarZ }, hallFloor);

    addQuad({ LeftLandingEndX, roomCeilingY, TatamiRoomNearZ },
        { TatamiRoomEndX,   roomCeilingY, TatamiRoomNearZ },
        { TatamiRoomEndX,   roomCeilingY, TatamiRoomFarZ },
        { LeftLandingEndX, roomCeilingY, TatamiRoomFarZ }, hallCeiling);

    auto roomWallAtX = [&](float x, float z1, float z2) {
        addQuad({ x, UpperFloorY, z1 }, { x, UpperFloorY, z2 },
            { x, roomCeilingY, z2 }, { x, roomCeilingY, z1 }, hallWall);
        };

    auto roomWallAtZ = [&](float z) {
        addQuad({ LeftLandingEndX, UpperFloorY, z },
            { TatamiRoomEndX,   UpperFloorY, z },
            { TatamiRoomEndX,   roomCeilingY, z },
            { LeftLandingEndX, roomCeilingY, z }, hallWall);
        };

    // 三面完整的墙，以及入口左右两段墙。
    roomWallAtZ(TatamiRoomFarZ);
    roomWallAtZ(TatamiRoomNearZ);
    roomWallAtX(TatamiRoomEndX, TatamiRoomFarZ, TatamiRoomNearZ);
    roomWallAtX(LeftLandingEndX, TatamiRoomFarZ, TatamiDoorMinZ);
    roomWallAtX(LeftLandingEndX, TatamiDoorMaxZ, TatamiRoomNearZ);

    const std::size_t tatamiFurnishingsStart = vertices.size();
    // 书桌只画桌板和桌腿，桌下留空。
    const auto& desk = tatamiFurniture[0];
    addBox({ desk.low.x, desk.high.y - 0.06f, desk.low.z },
        desk.high, desk.color);

    for (float legX : {desk.low.x + 0.08f, desk.high.x - 0.08f}) {
        for (float legZ : {desk.low.z + 0.08f, desk.high.z - 0.08f}) {
            addBox({ legX - 0.03f, UpperFloorY,        legZ - 0.03f },
                { legX + 0.03f, desk.high.y - 0.06f, legZ + 0.03f }, desk.color);
        }
    }

    const auto& cabinet = tatamiFurniture[1];
    addBox(cabinet.low, cabinet.high, cabinet.color);

    const auto& bed = tatamiFurniture[2];
    addBox(bed.low, bed.high, bed.color);

    // 薄床垫和靠墙一端的枕头。
    addBox({ bed.low.x + 0.06f,  bed.high.y,         bed.low.z + 0.06f },
        { bed.high.x - 0.06f, bed.high.y + 0.10f, bed.high.z - 0.06f },
        { 0.74f, 0.68f, 0.50f });

    addBox({ bed.high.x - 0.42f, bed.high.y + 0.10f, bed.low.z + 0.20f },
        { bed.high.x - 0.12f, bed.high.y + 0.18f, bed.high.z - 0.20f },
        { 0.86f, 0.82f, 0.70f });

    // 书桌正上方的窗。深色长方体是窗框，浅色矩形是窗面。
    const float windowLowY = UpperFloorY + 1.04f;
    const float windowHighY = UpperFloorY + 2.12f;

    addBox({ TatamiRoomEndX - 0.08f, windowLowY,  desk.low.z },
        { TatamiRoomEndX - 0.01f, windowHighY, desk.high.z },
        { 0.37f, 0.30f, 0.24f });

    const float glassX = TatamiRoomEndX - 0.09f;
    addQuad({ glassX, windowLowY + 0.06f, desk.low.z + 0.06f },
        { glassX, windowLowY + 0.06f, desk.high.z - 0.06f },
        { glassX, windowHighY - 0.06f, desk.high.z - 0.06f },
        { glassX, windowHighY - 0.06f, desk.low.z + 0.06f },
        { 0.70f, 0.78f, 0.84f }, 2.0f);

    const SidePlacement tatami = tatamiPlacement(routes);
    for (std::size_t i = tatamiStart; i < vertices.size(); ++i) {
        auto& position = vertices[i].position;
        position.x = tatami.placeX(position.x);
        // When entering from the other side, keep the desk to the left of the cabinet.
        if (routes.tatamiRight() && i >= tatamiFurnishingsStart) {
            position.z = 2.0f * TatamiDoorCenterZ - position.z;
        }
    }

    const std::size_t roofStart = vertices.size();
    const glm::vec3 roofColor(0.47f, 0.44f, 0.37f);
    const glm::vec3 parapetColor(0.66f, 0.61f, 0.47f);
    const glm::vec3 facadeColor(0.61f, 0.55f, 0.40f);

    // 屋顶地板，顶面与右平台齐平。
    addBox({ RoofEdgeX,         UpperFloorY - 0.18f, RoofFarZ },
        { RightLandingEndX,  UpperFloorY,         RoofNearZ },
        roofColor);

    // 开口两边的外墙。平台正对的 4 米宽区域留空。
    auto addRoofEntranceWall = [&](float minZ, float maxZ) {
        addQuad({ RightLandingEndX, UpperFloorY,       minZ },
            { RightLandingEndX, UpperFloorY,       maxZ },
            { RightLandingEndX, UpperFloorY + top, maxZ },
            { RightLandingEndX, UpperFloorY + top, minZ },
            hallWall);
        };

    addRoofEntranceWall(RoofFarZ, ClassroomDoorZ);
    addRoofEntranceWall(LandingEndZ, RoofNearZ);

    // 三面低围墙。玩家能站在里面往下看。
    constexpr float ParapetHeight = 0.85f;
    constexpr float ParapetThickness = 0.15f;

    addBox({ RoofEdgeX,                   UpperFloorY,                  RoofFarZ },
        { RoofEdgeX + ParapetThickness, UpperFloorY + ParapetHeight, RoofNearZ },
        parapetColor);

    addBox({ RoofEdgeX + ParapetThickness, UpperFloorY,                  RoofFarZ },
        { RightLandingEndX,             UpperFloorY + ParapetHeight, RoofFarZ + ParapetThickness },
        parapetColor);

    addBox({ RoofEdgeX + ParapetThickness, UpperFloorY,                  RoofNearZ - ParapetThickness },
        { RightLandingEndX,             UpperFloorY + ParapetHeight, RoofNearZ },
        parapetColor);

    // 天井对面的教学楼外墙，从屋顶高度往下画六层。
    const float facadeX = RoofEdgeX - 8.0f;
    const float courtyardY = UpperFloorY - 18.0f;

    addBox({ facadeX - 1.5f, courtyardY, RoofFarZ },
        { facadeX,        UpperFloorY, RoofNearZ },
        facadeColor);

    // 天井底部铺一块地面，低头时能看到楼的底部。
    addBox({ facadeX,          courtyardY - 0.15f, RoofFarZ },
        { RightLandingEndX, courtyardY,         RoofNearZ },
        { 0.34f, 0.33f, 0.29f });

    // 每层五扇窗，少数窗户透出暗暖光。
    const float windowX = facadeX + 0.02f;

    for (int level = 0; level < 6; ++level) {
        const float levelTopY = UpperFloorY - level * 3.0f;
        const float windowBottomY = levelTopY - 2.15f;
        const float windowTopY = levelTopY - 0.85f;

        for (int column = 0; column < 5; ++column) {
            const float minZ = RoofFarZ + 1.9f + column * 3.4f;
            const float maxZ = minZ + 1.8f;
            const bool lit = (level + column * 2) % 7 == 0;

            const glm::vec3 glassColor = lit
                ? glm::vec3(0.64f, 0.53f, 0.32f)
                : glm::vec3(0.25f, 0.29f, 0.32f);

            addQuad({ windowX, windowBottomY, minZ },
                { windowX, windowBottomY, maxZ },
                { windowX, windowTopY,    maxZ },
                { windowX, windowTopY,    minZ },
                glassColor, lit ? 2.0f : 1.0f);
        }
    }

    const SidePlacement roof = roofPlacement(routes);
    for (std::size_t i = roofStart; i < vertices.size(); ++i) {
        vertices[i].position.x = roof.placeX(vertices[i].position.x);
    }

    const float linkCeilingY = UpperFloorY + top;

    auto addLinkFloorAndCeiling = [&](float minX, float maxX, float minZ, float maxZ) {
        addQuad({ minX, UpperFloorY, maxZ }, { maxX, UpperFloorY, maxZ },
            { maxX, UpperFloorY, minZ }, { minX, UpperFloorY, minZ }, hallFloor);

        addQuad({ minX, linkCeilingY, maxZ }, { maxX, linkCeilingY, maxZ },
            { maxX, linkCeilingY, minZ }, { minX, linkCeilingY, minZ }, hallCeiling);
        };

    auto addLinkWallAtZ = [&](float minX, float maxX, float z) {
        addQuad({ minX, UpperFloorY, z }, { maxX, UpperFloorY, z },
            { maxX, linkCeilingY, z }, { minX, linkCeilingY, z }, hallWall);
        };

    auto addLinkWallAtX = [&](float x, float minZ, float maxZ) {
        addQuad({ x, UpperFloorY, minZ }, { x, UpperFloorY, maxZ },
            { x, linkCeilingY, maxZ }, { x, linkCeilingY, minZ }, hallWall);
        };

    // 右平台短廊、横向走廊、左平台短廊。
    addLinkFloorAndCeiling(RightLandingEndX, RightRampEndX, LandingEndZ, UpperLinkNearZ);
    addLinkFloorAndCeiling(RightRampEndX, LeftRampEndX, UpperLinkFarZ, UpperLinkNearZ);
    addLinkFloorAndCeiling(LeftRampEndX, LeftLandingEndX, LandingEndZ, UpperLinkNearZ);

    // 横向走廊两侧的墙。
    addLinkWallAtZ(RightLandingEndX, LeftLandingEndX, UpperLinkNearZ);
    addLinkWallAtZ(RightRampEndX, LeftRampEndX, UpperLinkFarZ);

    // 两段短廊拐角内侧的墙。
    addLinkWallAtX(RightRampEndX, LandingEndZ, UpperLinkFarZ);
    addLinkWallAtX(LeftRampEndX, LandingEndZ, UpperLinkFarZ);

    // 左短廊外侧，上接榻榻米房间已有的墙。
    addLinkWallAtX(tatami.entrance, TatamiRoomNearZ, UpperLinkNearZ);

    for (auto& vertex : vertices) {
        vertex.position.x = routes.worldX(vertex.position.x);
    }
    return vertices;
}

void appendTatamiDog(std::vector<Vertex>& vertices)
{
    auto addEllipsoid = [&](glm::vec3 center, glm::vec3 radius, glm::vec3 color) {
        constexpr int bands = 12;
        constexpr int slices = 20;
        std::array<std::array<glm::vec3, slices>, bands + 1> rings;

        for (int band = 0; band <= bands; ++band) {
            const float latitude = glm::radians(-90.0f + 180.0f * band / bands);
            const float ringRadius = std::cos(latitude);
            for (int slice = 0; slice < slices; ++slice) {
                const float angle = glm::radians(360.0f * slice / slices);
                const glm::vec3 unit(ringRadius * std::cos(angle), std::sin(latitude),
                    ringRadius * std::sin(angle));
                rings[band][slice] = (center + radius * unit) * 0.74f;
            }
        }

        for (int band = 0; band < bands; ++band) {
            for (int slice = 0; slice < slices; ++slice) {
                const int next = (slice + 1) % slices;
                const auto& a = rings[band][slice];
                const auto& b = rings[band][next];
                const auto& c = rings[band + 1][next];
                const auto& d = rings[band + 1][slice];
                if (band > 0) {
                    vertices.insert(vertices.end(), {{a, color, 1.0f}, {b, color, 1.0f}, {c, color, 1.0f}});
                }
                if (band + 1 < bands) {
                    vertices.insert(vertices.end(), {{a, color, 1.0f}, {c, color, 1.0f}, {d, color, 1.0f}});
                }
            }
        }
    };

    const glm::vec3 fur(0.97f, 0.78f, 0.49f);
    const glm::vec3 ears(0.94f, 0.70f, 0.41f);
    const glm::vec3 cream(0.99f, 0.89f, 0.69f);
    const glm::vec3 dark(0.08f, 0.06f, 0.05f);
    const glm::vec3 pink(0.87f, 0.40f, 0.47f);

    addEllipsoid({0.20f, 0.12f, -0.13f}, {0.14f, 0.09f, 0.10f}, ears);
    addEllipsoid({0.0f, 0.22f, 0.0f}, {0.19f, 0.22f, 0.16f}, fur);
    addEllipsoid({0.0f, 0.20f, 0.140f}, {0.102f, 0.123f, 0.040f}, cream);
    addEllipsoid({0.0f, 0.51f, 0.065f}, {0.23f, 0.19f, 0.16f}, fur);
    addEllipsoid({0.0f, 0.632f, 0.076f}, {0.16f, 0.075f, 0.115f}, fur);
    addEllipsoid({0.0f, 0.462f, 0.205f}, {0.089f, 0.063f, 0.045f}, cream);
    addEllipsoid({0.0f, 0.482f, 0.250f}, {0.027f, 0.018f, 0.018f}, dark);
    addEllipsoid({0.0f, 0.434f, 0.240f}, {0.039f, 0.027f, 0.020f}, dark);
    addEllipsoid({0.0f, 0.424f, 0.254f}, {0.023f, 0.019f, 0.013f}, pink);

    for (float side : {-1.0f, 1.0f}) {
        addEllipsoid({side * 0.217f, 0.477f, 0.049f}, {0.109f, 0.162f, 0.113f}, ears);
        addEllipsoid({side * 0.183f, 0.583f, 0.037f}, {0.107f, 0.085f, 0.110f}, fur);
        addEllipsoid({side * 0.081f, 0.544f, 0.211f}, {0.034f, 0.044f, 0.026f}, dark);
        addEllipsoid({side * 0.081f - 0.008f, 0.557f, 0.234f}, {0.011f, 0.012f, 0.007f}, cream);
        addEllipsoid({side * 0.128f, 0.089f, 0.136f}, {0.092f, 0.089f, 0.105f}, fur);
        addEllipsoid({side * 0.128f, 0.076f, 0.223f}, {0.055f, 0.040f, 0.023f}, pink);
        addEllipsoid({side * 0.125f, 0.232f, 0.111f}, {0.074f, 0.119f, 0.077f}, fur);
    }
}

bool canStand(float worldX, float z, bool atUpperHeight, bool wasInUpperLink,
              const DeskPositions& desks, const RouteLayout& routes)
{
    const float x = routes.worldX(worldX);
    if (atUpperHeight && inUpperLink(x, z)) {
        return true;
    }

    if (wasInUpperLink && z > LandingEndZ - WallMargin) {
        return false;
    }

    // 屋顶边缘的围墙厚 0.15 米，另外留出玩家自己的半径。
    const float roofMargin = 0.15f + WallMargin;

    const float roofX = roofPlacement(routes).originalX(x);
    const bool inRoof =
        roofX >= RoofEdgeX + roofMargin &&
        roofX <= RightLandingEndX - WallMargin &&
        z >= RoofFarZ + roofMargin &&
        z <= RoofNearZ - roofMargin;

    const bool throughRoofEntrance =
        roofX >= RightLandingEndX - WallMargin &&
        roofX <= RightLandingEndX + WallMargin &&
        z >= ClassroomDoorZ + WallMargin &&
        z <= LandingEndZ - WallMargin;

    if (inRoof || throughRoofEntrance) {
        return true;
    }

    const float roomX = tatamiPlacement(routes).originalX(x);
    const bool inTatamiRoom =
        roomX >= LeftLandingEndX + WallMargin &&
        roomX <= TatamiRoomEndX - WallMargin &&
        z >= TatamiRoomFarZ + WallMargin &&
        z <= TatamiRoomNearZ - WallMargin;

    const bool throughTatamiDoor =
        roomX >= LeftLandingEndX - WallMargin &&
        roomX <= LeftLandingEndX + WallMargin &&
        z >= TatamiDoorMinZ + WallMargin &&
        z <= TatamiDoorMaxZ - WallMargin;

    if (inTatamiRoom || throughTatamiDoor) {
        const float furnitureZ = routes.tatamiRight() ? 2.0f * TatamiDoorCenterZ - z : z;
        for (const auto& furniture : tatamiFurniture) {
            const bool hitsFurniture =
                roomX >= furniture.low.x - WallMargin &&
                roomX <= furniture.high.x + WallMargin &&
                furnitureZ >= furniture.low.z - WallMargin &&
                furnitureZ <= furniture.high.z + WallMargin;

            if (hitsFurniture) {
                return false;
            }
        }

        return true;
    }

    // 讲台占用的范围，加上玩家半径。
    const bool hitsPodium =
        glm::abs(x - ClassroomCenterX) <= 0.85f + WallMargin &&
        z >= ClassroomBackZ + 0.40f - WallMargin &&
        z <= ClassroomBackZ + 1.05f + WallMargin;

    if (hitsPodium) {
        return false;
    }

    // 每套桌椅视为一块障碍物，玩家可以从组与组之间绕过。
    for (const glm::vec2& desk : desks) {
        const bool hitsDeskSet =
            glm::abs(x - desk.x) <= 0.45f + WallMargin &&
            z >= desk.y - 0.23f - WallMargin &&
            z <= desk.y + 0.68f + WallMargin;

        if (hitsDeskSet) {
            return false;
        }
    }

    const bool inLowerHall =
        x >= RightLandingEndX + WallMargin &&
        x <= LeftLandingEndX - WallMargin &&
        z >= ClassroomDoorZ + WallMargin &&
        z <= LandingEndZ - WallMargin;

    const bool inClassroom =
        x >= ClassroomMinX + WallMargin &&
        x <= ClassroomMaxX - WallMargin &&
        z >= ClassroomBackZ + WallMargin &&
        z <= ClassroomDoorZ - WallMargin;

    // 玩家经过坡底开口时，身体会同时占着两个区域。
    const bool throughLanding =
        x >= JunctionLeftX + WallMargin &&
        x <= TurnLeftX - WallMargin &&
        z >= LandingEndZ - WallMargin &&
        z <= LandingEndZ + WallMargin;

    // 教室门口同理，只在门洞宽度内允许跨过去。
    const bool throughClassroomDoor =
        x >= DoorMinX + WallMargin &&
        x <= DoorMaxX - WallMargin &&
        z >= ClassroomDoorZ - WallMargin &&
        z <= ClassroomDoorZ + WallMargin;

    if (inLowerHall || inClassroom || throughLanding || throughClassroomDoor) {
        return true;
    }
    if (routes.useDetour() && inDetour(x, z)) {
        return true;
    }

    const float junctionMinZ = routes.useDetour() ? JunctionFarZ : LandingEndZ;
    const float junctionMaxZ = JunctionNearZ + (routes.useDetour() ? WallMargin : -WallMargin);
    const bool inJunction =
        x >= JunctionLeftX + WallMargin &&
        x <= TurnLeftX - WallMargin &&
        z >= junctionMinZ + WallMargin &&
        z <= junctionMaxZ;

    if (inJunction) {
        return true;
    }

    if (z >= FarZ + WallMargin && z <= TurnFrontZ - WallMargin) {
        return x >= JunctionLeftX + WallMargin &&
            x <= HalfWidth - WallMargin;
    }

    if (z < FarZ + WallMargin || z > HallBackZ - WallMargin) {
        return false;
    }

    const float halfWidth =
        z <= NearZ + WallMargin ? HalfWidth : HallHalfWidth;
    return glm::abs(x) <= halfWidth - WallMargin;
}

float groundHeight(const glm::vec3& position, bool atUpperHeight, const RouteLayout& routes)
{
    const float x = routes.worldX(position.x);
    const float z = position.z;
    if (atUpperHeight && inUpperLink(x, z)) {
        return UpperFloorY;
    }

    if ((tatamiPlacement(routes).originalX(x) >= LeftLandingEndX - WallMargin &&
         z >= TatamiRoomFarZ && z <= TatamiRoomNearZ) ||
        (roofPlacement(routes).originalX(x) <= RightLandingEndX + WallMargin &&
         z >= RoofFarZ && z <= RoofNearZ)) {
        return UpperFloorY;
    }

    if (z >= ClassroomDoorZ && z <= LandingEndZ) {
        const float distanceUpRamp = std::max(LowerHallMinX - x, x - LowerHallMaxX);
        const float upProgress = glm::clamp(distanceUpRamp / UpRampLength, 0.0f, 1.0f);
        return LowerFloorY + UpRampRise * upProgress;
    }

    const bool onDetour = routes.useDetour() && inDetour(x, z);
    const float slopeTop = onDetour ? DetourSlopeTopZ : JunctionFarZ;
    const float slopeBottom = onDetour ? DetourSlopeBottomZ : SlopeEndZ;
    const float progress = glm::clamp((slopeTop - z) / (slopeTop - slopeBottom), 0.0f, 1.0f);
    return LowerFloorY * progress;
}

bool isUpperLevel(float eyeY)
{
    return eyeY >= UpperFloorY + EyeHeight - 0.10f;
}

void movePlayer(GLFWwindow* window, Camera& camera, float deltaTime,
    const DeskPositions& desks, const RouteLayout& routes)
{
    const int forward = (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        - (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS);
    const int sideways = (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        - (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS);

    if (forward == 0 && sideways == 0) {
        return;
    }

    const glm::vec3 flatForward = glm::normalize(
        glm::vec3(camera.Front.x, 0.0f, camera.Front.z));

    const glm::vec3 direction =
        flatForward * static_cast<float>(forward)
        + camera.Right * static_cast<float>(sideways);

    const glm::vec3 next =
        camera.Position
        + glm::normalize(direction) * camera.MovementSpeed * deltaTime;

    const bool atUpperHeight = isUpperLevel(camera.Position.y);
    const bool wasInUpperLink = atUpperHeight &&
        inUpperLink(routes.worldX(camera.Position.x), camera.Position.z);

    if (canStand(next.x, camera.Position.z, atUpperHeight, wasInUpperLink, desks, routes)) {
        camera.Position.x = next.x;
    }
    if (canStand(camera.Position.x, next.z, atUpperHeight, wasInUpperLink, desks, routes)) {
        camera.Position.z = next.z;
    }

    camera.Position.y = groundHeight(camera.Position, atUpperHeight, routes) + EyeHeight;
}

glm::vec3 tatamiFurniturePosition(glm::vec3 point, const RouteLayout& routes)
{
    point.x = routes.worldX(tatamiPlacement(routes).placeX(point.x));
    if (routes.tatamiRight()) {
        point.z = 2.0f * TatamiDoorCenterZ - point.z;
    }
    return point;
}

struct TatamiDog {
    glm::vec3 position;
    float heading;
    float bob = 0.0f;

    explicit TatamiDog(const RouteLayout& routes)
    {
        const auto& bed = tatamiFurniture[2];
        const glm::vec3 center = (bed.low + bed.high) * 0.5f;
        const float mattressY = bed.high.y + 0.10f;
        position = tatamiFurniturePosition({center.x, mattressY, center.z}, routes);
        const glm::vec3 leaving = tatamiFurniturePosition(
            {bed.low.x, mattressY, center.z}, routes) - position;
        heading = std::atan2(leaving.x, leaving.z);
    }

    void rememberPlayer(glm::vec3 previousEye, glm::vec3 eye, bool tracking,
        const RouteLayout& routes)
    {
        if (!tracking) {
            trail.clear();
            remainingDistance = 0.0f;
            return;
        }

        if (!trail.empty() && previousEye.x != eye.x && previousEye.z != eye.z) {
            // Player collision resolves X then Z. Keep the same bend in the trail.
            glm::vec3 corner(eye.x, 0.0f, previousEye.z);
            corner.y = groundHeight(corner, isUpperLevel(previousEye.y), routes);
            addTrailPoint(corner);
        }
        addTrailPoint({eye.x, eye.y - EyeHeight, eye.z});
    }

    void beginFollowing(const DeskPositions& desks, const RouteLayout& routes)
    {
        const auto& bed = tatamiFurniture[2];
        const float centerZ = (bed.low.z + bed.high.z) * 0.5f;
        const float mattressY = bed.high.y + 0.10f;
        const glm::vec3 edge = tatamiFurniturePosition(
            {bed.low.x + 0.19f, mattressY, centerZ}, routes);
        const glm::vec3 hop = tatamiFurniturePosition(
            {bed.low.x - 0.16f, mattressY + 0.14f, centerZ}, routes);
        const glm::vec3 landing = tatamiFurniturePosition(
            {bed.low.x - 0.50f, UpperFloorY, centerZ}, routes);

        if (!trail.empty() && canReachFromBed(landing, trail.back(), desks, routes)) {
            const glm::vec3 player = trail.back();
            trail.clear();
            trail.push_back(player);
        }
        trail.push_front(landing);
        trail.push_front(hop);
        trail.push_front(edge);
        leavingBedSegments = 3;

        remainingDistance = 0.0f;
        glm::vec3 previous = position;
        for (const glm::vec3& point : trail) {
            remainingDistance += glm::length(point - previous);
            previous = point;
        }
    }

    void update(float deltaTime)
    {
        if (showTime < 0.8f) {
            showTime += deltaTime;
            return;
        }

        const glm::vec3 before = position;
        float distanceBudget = 3.8f * deltaTime;
        float walkingDistance = 0.0f;
        while (distanceBudget > 0.0f && !trail.empty()) {
            const glm::vec3 offset = trail.front() - position;
            const float distance = glm::length(offset);
            const bool leavingBed = leavingBedSegments > 0;
            const float allowed = leavingBed ? distanceBudget
                : std::min(distanceBudget, std::max(0.0f, remainingDistance - 1.25f));
            if (allowed < distance) {
                position += offset * (allowed / distance);
                remainingDistance -= allowed;
                if (!leavingBed) {
                    walkingDistance += allowed;
                }
                break;
            }

            position = trail.front();
            trail.pop_front();
            remainingDistance = std::max(0.0f, remainingDistance - distance);
            distanceBudget -= distance;
            if (leavingBed) {
                --leavingBedSegments;
            } else {
                walkingDistance += distance;
            }
        }

        const glm::vec3 movement = position - before;
        if (movement.x * movement.x + movement.z * movement.z > 0.000001f) {
            const float target = std::atan2(movement.x, movement.z);
            const float difference = std::atan2(std::sin(target - heading), std::cos(target - heading));
            heading += glm::clamp(difference, -10.0f * deltaTime, 10.0f * deltaTime);
        }
        stepPhase += walkingDistance * 12.0f;
        const float targetBob = walkingDistance > 0.0f ? 0.024f * std::abs(std::sin(stepPhase)) : 0.0f;
        bob = glm::mix(bob, targetBob, std::min(1.0f, 16.0f * deltaTime));
    }

private:
    std::deque<glm::vec3> trail;
    float remainingDistance = 0.0f;
    float showTime = 0.0f;
    float stepPhase = 0.0f;
    int leavingBedSegments = 0;

    void addTrailPoint(const glm::vec3& point)
    {
        const glm::vec3& previous = trail.empty() ? position : trail.back();
        const float distance = glm::length(point - previous);
        if (distance > 0.0001f) {
            trail.push_back(point);
            remainingDistance += distance;
        }
    }

    static bool canReachFromBed(glm::vec3 from, glm::vec3 to,
        const DeskPositions& desks, const RouteLayout& routes)
    {
        const int checks = std::max(1, static_cast<int>(std::ceil(glm::length(to - from) / 0.10f)));
        for (int step = 1; step <= checks; ++step) {
            const glm::vec3 point = glm::mix(from, to, static_cast<float>(step) / checks);
            if (std::abs(point.y - UpperFloorY) > 0.02f ||
                !canStand(point.x, point.z, true, false, desks, routes)) {
                return false;
            }
        }
        return true;
    }
};

struct Minimap {
    GLuint texture = 0;
    GLuint vao = 0;
    glm::vec4 bounds; // Minimum X, minimum Z, maximum X, maximum Z.
};

std::array<GLubyte, 2> minimapFloorsAt(float worldX, float z,
                                      const DeskPositions& desks, const RouteLayout& routes)
{
    const float x = routes.worldX(worldX);
    const bool onLowerRoute = canStand(worldX, z, false, false, desks, routes);
    const bool onUpperLink = inUpperLink(x, z);
    const bool onUpperFloor = onLowerRoute &&
        isUpperLevel(groundHeight({worldX, 0.0f, z}, false, routes) + EyeHeight);
    const bool onRampApproach = onLowerRoute &&
        z >= ClassroomDoorZ && z <= LandingEndZ &&
        ((x >= RightLandingEndX && x < LowerHallMinX) ||
         (x <= LeftLandingEndX && x > LowerHallMaxX));

    // Dim the connecting ramps on the upper map and their landings on the lower map.
    const GLubyte lower = onLowerRoute && !onUpperFloor ? 255 : (onRampApproach ? 85 : 0);
    const GLubyte upper = onUpperLink || onUpperFloor ? 255 : (onRampApproach ? 85 : 0);
    return {lower, upper};
}

Minimap makeMinimap(const DeskPositions& desks, const RouteLayout& routes)
{
    const float roomEnd = routes.worldX(tatamiPlacement(routes).placeX(TatamiRoomEndX));
    const float roofEnd = routes.worldX(roofPlacement(routes).placeX(RoofEdgeX));
    const float minZ = std::min({ClassroomBackZ, TatamiRoomFarZ, RoofFarZ}) - 2.0f;

    Minimap map;
    map.bounds = {std::min(roomEnd, roofEnd) - 2.0f, minZ,
                  std::max(roomEnd, roofEnd) + 2.0f, HallBackZ + 2.0f};

    const float spanX = map.bounds.z - map.bounds.x;
    const float spanZ = map.bounds.w - map.bounds.y;
    const int textureWidth = static_cast<int>(std::ceil(spanX * 4.0f));
    const int textureHeight = static_cast<int>(std::ceil(spanZ * 4.0f));
    std::vector<GLubyte> pixels(static_cast<std::size_t>(textureWidth) * textureHeight * 2);

    for (int row = 0; row < textureHeight; ++row) {
        const float z = map.bounds.w - spanZ * (row + 0.5f) / textureHeight;
        for (int column = 0; column < textureWidth; ++column) {
            const float x = map.bounds.x + spanX * (column + 0.5f) / textureWidth;
            const auto floors = minimapFloorsAt(x, z, desks, routes);
            const std::size_t index = (static_cast<std::size_t>(row) * textureWidth + column) * 2;
            pixels[index] = floors[0];
            pixels[index + 1] = floors[1];
        }
    }

    glGenVertexArrays(1, &map.vao);
    glGenTextures(1, &map.texture);
    glBindTexture(GL_TEXTURE_2D, map.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG8, textureWidth, textureHeight,
                 0, GL_RG, GL_UNSIGNED_BYTE, pixels.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
    return map;
}

void drawMinimap(const Minimap& map, const Shader& shader, const Camera& camera,
                 int windowWidth, int windowHeight)
{
    constexpr int margin = 14;
    constexpr int padding = 10;
    constexpr int titleHeight = 24;

    const float spanX = map.bounds.z - map.bounds.x;
    const float spanZ = map.bounds.w - map.bounds.y;
    const float fitX = (std::min(340, windowWidth * 36 / 100) - 2 * padding) / spanX;
    const float fitZ = (std::min(290, windowHeight / 2) - 2 * padding - titleHeight) / spanZ;
    const float scale = std::min(fitX, fitZ);
    if (scale < 0.7f) {
        return;
    }

    const int mapWidth = static_cast<int>(spanX * scale);
    const int mapHeight = static_cast<int>(spanZ * scale);
    const int panelWidth = mapWidth + 2 * padding;
    const int panelHeight = mapHeight + 2 * padding + titleHeight;

    glViewport(windowWidth - panelWidth - margin, windowHeight - panelHeight - margin,
               panelWidth, panelHeight);
    glDisable(GL_DEPTH_TEST);
    shader.use();
    shader.setVec2("panelSize", static_cast<float>(panelWidth), static_cast<float>(panelHeight));
    shader.setVec4("mapRect", static_cast<float>(padding), static_cast<float>(padding),
                   static_cast<float>(mapWidth), static_cast<float>(mapHeight));
    shader.setVec2("playerUV", (camera.Position.x - map.bounds.x) / spanX,
                   (map.bounds.w - camera.Position.z) / spanZ);
    shader.setVec2("facing", glm::normalize(glm::vec2(camera.Front.x, -camera.Front.z)));
    shader.setBool("upperLevel", isUpperLevel(camera.Position.y));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, map.texture);
    glBindVertexArray(map.vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindTexture(GL_TEXTURE_2D, 0);
    glEnable(GL_DEPTH_TEST);
}

void mouseMoved(GLFWwindow* window, double x, double y)
{
    auto& player = *static_cast<Player*>(glfwGetWindowUserPointer(window));

    if (!player.firstMouse) {
        player.camera.ProcessMouseMovement(
            static_cast<float>(x - player.lastX),
            static_cast<float>(player.lastY - y));
    }

    player.lastX = x;
    player.lastY = y;
    player.firstMouse = false;
}

int main()
{
    std::mt19937 layoutRandom{std::random_device{}()};
    const RouteLayout routes{std::uniform_int_distribution<unsigned int>(0, 7)(layoutRandom)};

    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW.\n";
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1000, 650, "Straight Corridor",
        nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create the window.\n";
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        std::cerr << "Failed to initialize GLAD.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    Shader shader("shaders/corridor.vert", "shaders/corridor.frag");
    GLint linked = GL_FALSE;
    glGetProgramiv(shader.ID, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        std::cerr << "Check the shader files and the working directory.\n";
        glDeleteProgram(shader.ID);
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    Shader minimapShader("shaders/minimap.vert", "shaders/minimap.frag");
    glGetProgramiv(minimapShader.ID, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        std::cerr << "The minimap shader could not be loaded.\n";
        glDeleteProgram(minimapShader.ID);
        glDeleteProgram(shader.ID);
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    minimapShader.use();
    minimapShader.setInt("floorMap", 0);

    const float ceilingLampY = CeilingHeight - 0.15f;
    const float lowerLampY = LowerFloorY + ceilingLampY;
    const float upperLampY = UpperFloorY + ceilingLampY;
    const float rampLampY = (LowerFloorY + UpperFloorY) * 0.5f + ceilingLampY;

    const float lowerHallZ = (LandingEndZ + ClassroomDoorZ) * 0.5f;
    const float linkCenterZ = (UpperLinkFarZ + UpperLinkNearZ) * 0.5f;

    const float leftPlatformX = (LeftRampEndX + LeftLandingEndX) * 0.5f;
    const float rightPlatformX = (RightRampEndX + RightLandingEndX) * 0.5f;

    const SidePlacement tatami = tatamiPlacement(routes);
    const float tatamiDoorX = routes.worldX(tatami.entrance);
    const float tatamiFarX = routes.worldX(tatami.placeX(TatamiRoomEndX));
    const glm::vec3 tatamiRoomMin(std::min(tatamiDoorX, tatamiFarX), UpperFloorY, TatamiRoomFarZ);
    const glm::vec3 tatamiRoomMax(std::max(tatamiDoorX, tatamiFarX),
        UpperFloorY + CeilingHeight, TatamiRoomNearZ);

    std::vector<glm::vec3> lamps = {
        {0.0f, ceilingLampY, FarZ * 0.23f},
        {0.0f, ceilingLampY, FarZ * 0.52f},
        {0.0f, ceilingLampY, FarZ * 0.81f},
        {0.0f, ceilingLampY, HallBackZ * 0.5f},

        {(TurnLeftX - HalfWidth) * 0.5f, ceilingLampY, (FarZ + TurnFrontZ) * 0.5f},
        {ClassroomCenterX, ceilingLampY, (JunctionFarZ + FarZ) * 0.5f},
        {ClassroomCenterX, ceilingLampY, (JunctionNearZ + TurnFrontZ) * 0.5f},
        {ClassroomCenterX, lowerLampY, (SlopeEndZ + LandingEndZ) * 0.5f},

        {(LowerHallMinX + ClassroomCenterX) * 0.5f, lowerLampY, lowerHallZ},
        {(LowerHallMaxX + ClassroomCenterX) * 0.5f, lowerLampY, lowerHallZ},
        {ClassroomCenterX, lowerLampY, ClassroomBackZ + 3.0f},

        {(LowerHallMaxX + LeftRampEndX) * 0.5f, rampLampY, lowerHallZ},
        {leftPlatformX, upperLampY, lowerHallZ},
        {(LowerHallMinX + RightRampEndX) * 0.5f, rampLampY, lowerHallZ},
        {rightPlatformX, upperLampY, lowerHallZ},

        {rightPlatformX, upperLampY, linkCenterZ},
        {glm::mix(RightRampEndX, LeftRampEndX, 0.17f), upperLampY, linkCenterZ},
        {glm::mix(RightRampEndX, LeftRampEndX, 0.34f), upperLampY, linkCenterZ},
        {glm::mix(RightRampEndX, LeftRampEndX, 0.66f), upperLampY, linkCenterZ},
        {glm::mix(RightRampEndX, LeftRampEndX, 0.83f), upperLampY, linkCenterZ},
        {leftPlatformX, upperLampY, linkCenterZ}
    };

    if (routes.useDetour()) {
        const float detourCenterX = (DetourOuterX + DetourInnerX) * 0.5f;
        lamps.push_back({(DetourInnerX + JunctionLeftX) * 0.5f, ceilingLampY,
                         (JunctionNearZ + DetourBendZ) * 0.5f});
        lamps.push_back({detourCenterX, ceilingLampY, (JunctionNearZ + DetourSlopeTopZ) * 0.5f});
        lamps.push_back({detourCenterX, ceilingLampY + LowerFloorY * 0.5f,
                         (DetourSlopeTopZ + DetourSlopeBottomZ) * 0.5f});
        lamps.push_back({detourCenterX, lowerLampY, (DetourSlopeBottomZ + SlopeEndZ) * 0.5f});
        lamps.push_back({(DetourInnerX + JunctionLeftX) * 0.5f, lowerLampY,
                         (SlopeEndZ + LandingEndZ) * 0.5f});
    }

    const int tatamiLampIndex = static_cast<int>(lamps.size());
    lamps.push_back({tatami.placeX((LeftLandingEndX + TatamiRoomEndX) * 0.5f),
                     upperLampY, lowerHallZ});

    shader.use();
    shader.setInt("tatamiLampIndex", tatamiLampIndex);
    shader.setVec3("tatamiRoomMin", tatamiRoomMin);
    shader.setVec3("tatamiRoomMax", tatamiRoomMax);
    shader.setInt("lampCount", static_cast<int>(lamps.size()));
    for (std::size_t i = 0; i < lamps.size(); ++i) {
        lamps[i].x = routes.worldX(lamps[i].x);
        shader.setVec3("lampPositions[" + std::to_string(i) + "]", lamps[i]);
    }

    shader.setVec2("roofEntrance", routes.worldX(roofPlacement(routes).entrance), lowerHallZ);
    shader.setFloat("roofOutwardDirection", routes.tatamiRight() ? 1.0f : -1.0f);

    std::cout << "Route " << routes.id + 1 << "/8"
        << " | Entry turn: " << (routes.entranceRight() ? "right" : "left")
        << " | Downhill at T: " << (routes.rampLeft() ? "left" : "right")
        << " | Tatami from classroom: " << (routes.tatamiRight() ? "right" : "left") << '\n';

    Player player;
    glfwSetWindowUserPointer(window, &player);
    glfwSetCursorPosCallback(window, mouseMoved);
    glfwSetWindowFocusCallback(window, [](GLFWwindow* target, int) {
        static_cast<Player*>(glfwGetWindowUserPointer(target))->firstMouse = true;
        });
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSwapInterval(1);
    glEnable(GL_DEPTH_TEST);

    const DeskPositions desks = makeDeskPositions();
    auto vertices = makeCorridor(desks, routes);
    const GLsizei corridorVertexCount = static_cast<GLsizei>(vertices.size());
    appendTatamiDog(vertices);
    const GLsizei fullVertexCount = static_cast<GLsizei>(vertices.size());
    const Minimap minimap = makeMinimap(desks, routes);
    GLuint vao = 0;
    GLuint vbo = 0;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex),
        vertices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
        reinterpret_cast<const void*>(offsetof(Vertex, position)));
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
        reinterpret_cast<const void*>(offsetof(Vertex, color)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex),
        reinterpret_cast<const void*>(offsetof(Vertex, useObjectColor)));
    glEnableVertexAttribArray(2);

    double lastTime = glfwGetTime();
    double titleSampleStart = lastTime;
    int framesSinceTitleUpdate = 0;
    TatamiLighting tatamiLighting;
    TatamiDog dog(routes);

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            break;
        }

        const double now = glfwGetTime();
        const float deltaTime = std::min(static_cast<float>(now - lastTime), 0.05f);
        lastTime = now;

        const glm::vec3 previousEye = player.camera.Position;
        if (glfwGetWindowAttrib(window, GLFW_FOCUSED)) {
            movePlayer(window, player.camera, deltaTime, desks, routes);
        }

        const glm::vec3& eye = player.camera.Position;
        const bool insideTatami = glm::all(glm::greaterThan(eye, tatamiRoomMin))
            && glm::all(glm::lessThan(eye, tatamiRoomMax));
        const bool wasDogVisible = tatamiLighting.dogVisible;
        tatamiLighting.update(insideTatami, deltaTime);
        dog.rememberPlayer(previousEye, eye, insideTatami || tatamiLighting.dogVisible, routes);
        if (!wasDogVisible && tatamiLighting.dogVisible) {
            dog.beginFollowing(desks, routes);
        }
        if (tatamiLighting.dogVisible) {
            dog.update(deltaTime);
        }

        const double sampleSeconds = now - titleSampleStart;

        if (sampleSeconds >= 0.5 && framesSinceTitleUpdate > 0) {
            const double fps = framesSinceTitleUpdate / sampleSeconds;
            const auto& position = player.camera.Position;

            std::ostringstream title;
            title << "Old School | FPS: "
                << std::fixed << std::setprecision(0) << fps
                << " | Position ("
                << std::setprecision(2)
                << position.x << ", " << position.y << ", " << position.z << ')';

            glfwSetWindowTitle(window, title.str().c_str());

            framesSinceTitleUpdate = 0;
            titleSampleStart = now;
        }

        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width == 0 || height == 0) {
            glfwWaitEvents();
            continue;
        }

        glViewport(0, 0, width, height);
        glClearColor(0.29f, 0.34f, 0.40f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        shader.use();
        shader.setFloat("tatamiLampStrength", tatamiLighting.strength);
        shader.setMat4("view", player.camera.GetViewMatrix());
        shader.setMat4("projection", glm::perspective(
            glm::radians(player.camera.Zoom),
            static_cast<float>(width) / height, 0.05f, 60.0f));

        glBindVertexArray(vao);
        shader.setMat4("model", glm::mat4(1.0f));
        glDrawArrays(GL_TRIANGLES, 0, corridorVertexCount);
        if (tatamiLighting.dogVisible) {
            const glm::vec3 dogPosition = dog.position + glm::vec3(0.0f, dog.bob, 0.0f);
            const glm::mat4 translated = glm::translate(glm::mat4(1.0f), dogPosition);
            shader.setMat4("model", glm::rotate(translated, dog.heading, glm::vec3(0.0f, 1.0f, 0.0f)));
            glDrawArrays(GL_TRIANGLES, corridorVertexCount, fullVertexCount - corridorVertexCount);
        }
        drawMinimap(minimap, minimapShader, player.camera, width, height);
        glfwSwapBuffers(window);
        ++framesSinceTitleUpdate;
    }

    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
    glDeleteTextures(1, &minimap.texture);
    glDeleteVertexArrays(1, &minimap.vao);
    glDeleteProgram(minimapShader.ID);
    glDeleteProgram(shader.ID);
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
