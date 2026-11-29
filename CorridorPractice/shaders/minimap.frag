#version 330 core

in vec2 panelUV;
out vec4 fragmentColor;

uniform sampler2D floorMap;
uniform vec2 panelSize;
uniform vec4 mapRect;
uniform vec2 playerUV;
uniform vec2 facing;
uniform bool upperLevel;

float roundedRect(vec2 pixel, vec2 origin, vec2 size, float radius)
{
    vec2 distance = abs(pixel - origin - size * 0.5) - (size * 0.5 - radius);
    return length(max(distance, 0.0)) + min(max(distance.x, distance.y), 0.0) - radius;
}

// A 3 by 5 pixel glyph, packed row by row from top left to bottom right.
float glyph(vec2 pixel, int bitmap)
{
    ivec2 cell = ivec2(floor(pixel * 0.5));
    if (cell.x < 0 || cell.x >= 3 || cell.y < 0 || cell.y >= 5) {
        return 0.0;
    }
    int bit = cell.y * 3 + (2 - cell.x);
    return float((bitmap >> bit) & 1);
}

void main()
{
    vec2 pixel = panelUV * panelSize;
    float panelEdge = roundedRect(pixel, vec2(0.0), panelSize, 7.0);
    if (panelEdge > 0.0) {
        discard;
    }

    vec3 color = mix(vec3(0.09, 0.09, 0.075), vec3(0.42, 0.38, 0.28),
                     smoothstep(-1.5, -0.4, panelEdge));
    vec2 mapUV = (pixel - mapRect.xy) / mapRect.zw;

    if (all(greaterThanEqual(mapUV, vec2(0.0))) && all(lessThanEqual(mapUV, vec2(1.0)))) {
        vec2 floorValues = texture(floorMap, mapUV).rg;
        float route = upperLevel ? floorValues.g : floorValues.r;
        vec3 routeColor = upperLevel ? vec3(0.71, 0.69, 0.51) : vec3(0.67, 0.57, 0.39);
        color = mix(vec3(0.06, 0.058, 0.048), routeColor, route);

        // Keep the marker the same size in pixels, whatever the map scale.
        vec2 delta = (mapUV - playerUV) * mapRect.zw;
        vec2 local = vec2(dot(delta, vec2(facing.y, -facing.x)), dot(delta, facing));
        float arrowEdge = max(-4.0 - local.y, max(local.y - 8.0,
                              abs(local.x) - 0.46 * (8.0 - local.y)));
        float markerBase = 1.0 - smoothstep(8.0, 9.0, length(delta));
        float arrow = 1.0 - smoothstep(-0.5, 0.5, arrowEdge);
        color = mix(color, vec3(0.08, 0.06, 0.035), markerBase * 0.90);
        color = mix(color, vec3(1.0, 0.79, 0.35), arrow);
    }

    vec2 badgeOrigin = vec2(10.0, panelSize.y - 24.0);
    float badge = 1.0 - smoothstep(-0.5, 0.5,
        roundedRect(pixel, badgeOrigin, vec2(29.0, 17.0), 3.0));
    color = mix(color, vec3(0.31, 0.27, 0.18), badge);

    vec2 label = pixel - badgeOrigin - vec2(7.0, 4.0);
    float ink = glyph(label, upperLevel ? 0x73E7 : 0x2C97)
              + glyph(label - vec2(8.0, 0.0), 0x79A4);
    color = mix(color, vec3(0.96, 0.90, 0.75), ink);

    fragmentColor = vec4(color, 1.0);
}
