#version 440
// Filtre « HD » : rééchantillonnage bicubique (Catmull-Rom, 5 lectures) + accentuation locale
// bornée par le voisinage (pas de halos). Appliqué à la taille réelle d'affichage (jusqu'à la 4K).
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 texSize;
    float sharpness;
} ubuf;
layout(binding = 1) uniform sampler2D source;

void main() {
    vec2 ts = ubuf.texSize;
    vec2 pos = qt_TexCoord0 * ts;
    vec2 c = floor(pos - 0.5) + 0.5;      // centre du texel le plus proche (en bas à gauche)
    vec2 f = pos - c;

    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    vec2 w3 = f * f * (-0.5 + 0.5 * f);
    vec2 w12 = w1 + w2;
    vec2 off12 = w2 / w12;

    vec2 t0 = (c - 1.0) / ts;
    vec2 t3 = (c + 2.0) / ts;
    vec2 t12 = (c + off12) / ts;

    float wa = w12.x * w0.y, wb = w0.x * w12.y, wc = w12.x * w12.y, wd = w3.x * w12.y, we = w12.x * w3.y;
    vec3 base = texture(source, vec2(t12.x, t0.y)).rgb * wa
              + texture(source, vec2(t0.x, t12.y)).rgb * wb
              + texture(source, vec2(t12.x, t12.y)).rgb * wc
              + texture(source, vec2(t3.x, t12.y)).rgb * wd
              + texture(source, vec2(t12.x, t3.y)).rgb * we;
    base /= (wa + wb + wc + wd + we);

    // voisinage du texel central : sert de borne et de référence de netteté
    vec2 px = 1.0 / ts;
    vec2 uv = (c + step(0.5, f)) / ts;    // texel le plus proche du point
    vec3 m  = texture(source, uv).rgb;
    vec3 n  = texture(source, uv + vec2(0.0, -px.y)).rgb;
    vec3 s  = texture(source, uv + vec2(0.0,  px.y)).rgb;
    vec3 e  = texture(source, uv + vec2( px.x, 0.0)).rgb;
    vec3 w  = texture(source, uv + vec2(-px.x, 0.0)).rgb;
    vec3 mn = min(m, min(min(n, s), min(e, w)));
    vec3 mx = max(m, max(max(n, s), max(e, w)));
    vec3 low = (m + n + s + e + w) * 0.2;

    vec3 col = base + ubuf.sharpness * (base - low);
    col = clamp(col, mn, mx);
    fragColor = vec4(col, 1.0) * ubuf.qt_Opacity;
}
