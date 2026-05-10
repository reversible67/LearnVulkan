#version 450

layout(push_constant) uniform PreviewPushConstants {
    float scaleX;
    float scaleY;
    float panX;
    float panY;
} preview;

layout(location = 0) out vec2 fragTexCoord;

void main() {
    vec2 positions[6] = vec2[](
        vec2(-1.0, -1.0),
        vec2(1.0, -1.0),
        vec2(1.0, 1.0),
        vec2(-1.0, -1.0),
        vec2(1.0, 1.0),
        vec2(-1.0, 1.0)
    );

    vec2 texCoords[6] = vec2[](
        vec2(0.0, 0.0),
        vec2(1.0, 0.0),
        vec2(1.0, 1.0),
        vec2(0.0, 0.0),
        vec2(1.0, 1.0),
        vec2(0.0, 1.0)
    );

    vec2 scaledPosition = vec2(
        positions[gl_VertexIndex].x * preview.scaleX + preview.panX,
        positions[gl_VertexIndex].y * preview.scaleY + preview.panY
    );

    gl_Position = vec4(scaledPosition, 0.0, 1.0);
    fragTexCoord = texCoords[gl_VertexIndex];
}
