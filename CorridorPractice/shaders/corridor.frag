#version 330 core

in vec3 worldPosition;
in vec3 surfaceColor;
flat in float useObjectColor;

out vec4 fragmentColor;

uniform mat4 view;
uniform vec3 lampPositions[27];
uniform int lampCount;
uniform int tatamiLampIndex;
uniform float tatamiLampStrength;
uniform vec3 tatamiRoomMin;
uniform vec3 tatamiRoomMax;
uniform vec2 roofEntrance;
uniform float roofOutwardDirection;

float noiseHash(vec2 coordinate)
{
    vec3 p = fract(coordinate.xyx * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

float valueNoise(vec2 coordinate)
{
    vec2 cell = floor(coordinate);
    vec2 weight = fract(coordinate);
    weight = weight * weight * (3.0 - 2.0 * weight);

    float lower = mix(noiseHash(cell), noiseHash(cell + vec2(1.0, 0.0)), weight.x);
    float upper = mix(noiseHash(cell + vec2(0.0, 1.0)), noiseHash(cell + vec2(1.0, 1.0)), weight.x);
    return mix(lower, upper, weight.y);
}

float wallTone(vec2 wallUV)
{
    vec2 footprint = fwidth(wallUV);
    float pixelWidth = max(footprint.x, footprint.y);

    // Fade small details when they become too fine to resolve at a distance.
    float mottling = (valueNoise(wallUV * vec2(1.5, 1.2)) - 0.5) * 0.31;
    float mottlingWeight = 1.0 - smoothstep(0.25, 0.60, pixelWidth);
    float flecks = (valueNoise(wallUV * vec2(15.0, 20.0)) - 0.5) * 0.22;
    float fleckWeight = 1.0 - smoothstep(0.022, 0.050, pixelWidth);
    return 1.0 + mottling * mottlingWeight + flecks * fleckWeight;
}

void main()
{
    vec3 position = worldPosition;
    vec3 normal = normalize(cross(dFdx(position), dFdy(position)));

    bool isObject = useObjectColor > 0.5;
    bool isFloor = !isObject && normal.y > 0.5;
    bool isCeiling = !isObject && normal.y < -0.5;

    vec2 wallUV = vec2(abs(normal.x) > abs(normal.z) ? position.z : position.x, position.y);
    float wallpaperTone = wallTone(wallUV);

    vec3 material = vec3(0.78, 0.69, 0.43) * wallpaperTone;
    if (isObject) {
        float value = dot(surfaceColor, vec3(0.2126, 0.7152, 0.0722));
        material = mix(surfaceColor, vec3(value), 0.48);
    } else if (isFloor) {
        material = vec3(0.51, 0.45, 0.32);
    } else if (isCeiling) {
        material = vec3(0.60, 0.55, 0.43);
    }

    if (isCeiling) {
        vec2 cell = fract(position.xz / vec2(1.0, 1.2));
        vec2 edge = min(cell, 1.0 - cell);
        float tile = smoothstep(0.0, 0.045, min(edge.x, edge.y));
        material *= mix(0.94, 1.0, tile);
    }

    vec3 light = vec3(0.67, 0.64, 0.55);
    const vec3 lampColor = vec3(1.0, 0.98, 0.87);
    float lampPanel = 0.0;
    const vec3 boundaryTolerance = vec3(0.01);
    bool insideTatami = all(greaterThanEqual(position, tatamiRoomMin - boundaryTolerance))
                     && all(lessThanEqual(position, tatamiRoomMax + boundaryTolerance));
    if (insideTatami) {
        light *= mix(0.40, 1.0, tatamiLampStrength);
    }

    for (int i = 0; i < lampCount; ++i) {
        vec3 toLamp = lampPositions[i] - position;
        float distanceSquared = dot(toLamp, toLamp);
        float lampDistance = sqrt(distanceSquared);
        if (lampDistance >= 12.0) {
            continue;
        }

        float diffuse = max(dot(normal, toLamp) / max(lampDistance, 0.001), 0.0);
        float attenuation = (1.0 - smoothstep(7.0, 12.0, lampDistance))
                          / (1.0 + 0.24 * lampDistance + 0.22 * distanceSquared);

        float lampStrength = insideTatami && i == tatamiLampIndex ? tatamiLampStrength : 1.0;
        light += lampColor * (1.9 * lampStrength * diffuse * attenuation);
        if (isCeiling && abs(toLamp.y) < 0.45) {
            vec2 offset = abs(toLamp.xz);
            if (offset.x < 0.65 && offset.y < 0.36) {
                lampPanel = max(lampPanel, lampStrength);
            }

            light += lampColor * (0.24 * lampStrength * exp(-1.5 * dot(offset, offset)));
        }
    }

    vec3 color = material * light;
    float distanceToCamera = length((view * vec4(position, 1.0)).xyz);
    float haze = 0.09 * smoothstep(7.0, 25.0, distanceToCamera);
    color = mix(color, vec3(0.49, 0.44, 0.31), haze);
    color = mix(color, vec3(0.99, 0.98, 0.89), lampPanel);

    if (useObjectColor > 1.5) {
        float value = dot(surfaceColor, vec3(0.2126, 0.7152, 0.0722));
        color = mix(surfaceColor, value * vec3(0.86, 1.03, 1.07), 0.84);
    }

    vec3 eye = -transpose(mat3(view)) * view[3].xyz;
    float relativeX = (roofEntrance.x - eye.x) * roofOutwardDirection;
    float relativeZ = eye.z - roofEntrance.y;
    float fogAlongX = smoothstep(-4.0, -0.8, relativeX)
                    * (1.0 - smoothstep(1.0, 4.0, relativeX));

    float fogAcrossZ = 1.0 - smoothstep(1.0, 2.0, abs(relativeZ));
    float fogAtUpperLevel = smoothstep(3.4, 4.25, eye.y);
    float fogAmount = 0.78 * fogAlongX * fogAcrossZ * fogAtUpperLevel;
    float distanceFade = 1.0 - exp(-0.50 * distanceToCamera);
    color = mix(color, vec3(0.72, 0.66, 0.49), fogAmount * distanceFade);

    // Combine fine grain with softer noise that stretches along each video row.
    vec2 pixel = gl_FragCoord.xy;
    float fineGrain = noiseHash(floor(pixel)) - 0.5;
    float tapeNoise = valueNoise(pixel / vec2(5.0, 1.6)) - 0.5;
    float brightness = dot(color, vec3(0.2126, 0.7152, 0.0722));
    float grainMask = smoothstep(0.06, 0.21, brightness)
                    * (1.0 - smoothstep(0.72, 0.98, brightness));
    vec3 grain = vec3(fineGrain * 0.052) + tapeNoise * vec3(0.023, 0.016, 0.028);
    color += grainMask * grain;
    fragmentColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}
