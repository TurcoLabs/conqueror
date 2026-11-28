// ExactFill.cqsh (kamera hareket ederken) ve ExactFillStill.cqsh (dururken) ortak bildirimleri ve işlevleri
#ifndef CQ_EXACT_FILL_COMMON
#define CQ_EXACT_FILL_COMMON
in vec2 v_UV;

uniform sampler2D u_Current;         // iç çözünürlükte titreşimli kare (LDR)
uniform sampler2D u_Depth;           // iç çözünürlükte derinlik (titreşimli)
uniform sampler2D u_History;         // TAAU'nun önceki çıktısı (çıktı çözünürlüğünde)
uniform sampler2D u_ExactRange;      // bu karenin tam derinliği: piksel başına en yakın / en uzak uzaklık (1e30 gökyüzü)
uniform sampler2D u_ExactPrevRange;  // önceki karenin
uniform int u_HasExactPrev = 0;
uniform sampler2D u_FarHistPrev;     // 352: önceki karenin uzak yüzey renk geçmişi
uniform int u_HasFarHistPrev = 0;
uniform sampler2D u_ExactWide;       // u_ExactRange'in 5x5 çıktı pikselindeki en yakını / en uzağı (u_Still)
uniform sampler2D u_ExactShare;      // örneklerin en yakın yüzeye düşen payı (u_Still)
uniform mat4 u_InvViewProj;          // titreşimli ters görüş-izdüşüm (iç derinlik)
uniform mat4 u_InvViewProjNow;       // titreşimsiz ters görüş-izdüşüm
uniform mat4 u_PrevViewProj;         // önceki karenin titreşimsiz görüş-izdüşümü
uniform vec2 u_ProjZ;                // uzaklık = y / (z_ndc + x)
uniform vec2 u_InTexel;
uniform vec2 u_OutTexel;
uniform vec2 u_JitterUV;

float ViewW(vec2 uv, float depth)
{
    vec4 w = u_InvViewProj * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    return 1.0 / max(abs(w.w), 1e-8);
}

// İç örnek dist uzaklığındaki yüzeyde mi; other: pikselin öbür (yakın) yüzeyi, örnek ona daha yakınsa onun sayılır (352: iki yüzeyli eşiği %2,
// tolerans %3; TAAU'nun yüzey gruplarıyla aynı)
bool OnSurface(ivec2 t, float dist, bool sky, float other)
{
    float dep = texelFetch(u_Depth, t, 0).r;
    if (sky)
        return dep >= 1.0;
    if (dep >= 1.0)
        return false;
    float w = ViewW((vec2(t) + 0.5) * u_InTexel, dep);
    return abs(w - dist) < 0.03 * dist + 0.02 && !(other < 1e29 && abs(w - other) < abs(w - dist));
}

// Uzak yüzeyin rengi 5x5'in dış halkasından, yoksa yüzeyin önceki yerindeki geçmişten (a 1: bulundu)
vec4 FarColor(float dN, float dF, bool fSky, vec2 inPos, ivec2 base, ivec2 inMax)
{
    vec3 sum = vec3(0.0);
    float wsum = 0.0;
    for (int k = 0; k < 8; ++k)
    {
        ivec2 o = k < 4 ? ivec2((k & 1) * 4 - 2, (k >> 1) * 4 - 2) : ((k & 1) == 0 ? ivec2((k & 2) - 1, 0) * 2 : ivec2(0, (k & 2) - 1) * 2);
        ivec2 t = clamp(base + o, ivec2(0), inMax);
        if (!OnSurface(t, dF, fSky, dN))
            continue;
        vec2 d = (vec2(t) - inPos) * (u_InTexel / u_OutTexel);
        float w = exp(-0.7 * dot(d, d));
        sum += max(texelFetch(u_Current, t, 0).rgb, vec3(0.0)) * w;
        wsum += w;
    }
    if (wsum > 0.0)
    {
        return vec4(sum / wsum, 1.0);
    }
    if (u_HasExactPrev == 0)
        return vec4(0.0);
    // Yüzeyin önceki yeri
    float zNdc = fSky ? 0.999999 : u_ProjZ.y / dF - u_ProjZ.x;
    vec4 wp = u_InvViewProjNow * vec4(v_UV * 2.0 - 1.0, zNdc, 1.0);
    wp /= wp.w;
    vec4 pc = u_PrevViewProj * wp;
    vec2 puv = pc.xy / pc.w * 0.5 + 0.5;
    if (pc.w <= 0.0 || any(lessThan(puv, vec2(0.0))) || any(greaterThan(puv, vec2(1.0))))
        return vec4(0.0);
    ivec2 psz = textureSize(u_ExactPrevRange, 0);
    vec2 pp = puv * vec2(psz) - 0.5;
    ivec2 p0 = ivec2(floor(pp));
    float best = 1e9;
    vec3 color = vec3(0.0);
    for (int k = 0; k < 4; ++k)
    {
        ivec2 q = clamp(p0 + ivec2(k & 1, k >> 1), ivec2(0), psz - 1);
        vec2 rr = texelFetch(u_ExactPrevRange, q, 0).rg;
        bool single = rr.x > 1e29 || rr.y <= rr.x * 1.02 + 0.02;
        bool match = fSky ? rr.x > 1e29 : (single && abs(rr.x - pc.w) < 0.03 * pc.w + 0.02);
        float dq = length(vec2(q) - pp);
        if (match && dq < best)
        {
            best = dq;
            color = max(texelFetch(u_History, q, 0).rgb, vec3(0.0));
        }
    }
    if (best > 1e8 && fSky)
        for (int k = 0; k < 7; ++k)
        {
            ivec2 q = clamp(p0 + ivec2(0, k - 3), ivec2(0), psz - 1);
            if (texelFetch(u_ExactPrevRange, q, 0).r <= 1e29)
                continue;
            float dq = length(vec2(q) - pp);
            if (dq < best)
            {
                best = dq;
                color = max(texelFetch(u_History, q, 0).rgb, vec3(0.0));
            }
        }
    return best < 1e8 ? vec4(color, 1.0) : vec4(0.0);
}

// 352: uzak yüzeyin önceki karedeki saklı rengi: yüzeyin bu pikseldeki noktasının önceki yeri, orada iki yüzeyli ve uzak yüzeyi aynı uzaklıkta
// olan pikselin geçmişi (rgb, a yaşı + 1; 0 yok)
vec4 FarHistoryAt(float dF, bool fSky)
{
    if (u_HasFarHistPrev == 0 || u_HasExactPrev == 0)
        return vec4(0.0);
    float zNdc = fSky ? 0.999999 : u_ProjZ.y / dF - u_ProjZ.x;
    vec4 wp = u_InvViewProjNow * vec4(v_UV * 2.0 - 1.0, zNdc, 1.0);
    wp /= wp.w;
    vec4 pc = u_PrevViewProj * wp;
    vec2 puv = pc.xy / pc.w * 0.5 + 0.5;
    if (pc.w <= 0.0 || any(lessThan(puv, vec2(0.0))) || any(greaterThan(puv, vec2(1.0))))
        return vec4(0.0);
    ivec2 psz = textureSize(u_ExactPrevRange, 0);
    vec2 pp = puv * vec2(psz) - 0.5;
    ivec2 p0 = ivec2(floor(pp));
    float best = 1e9;
    vec4 res = vec4(0.0);
    for (int k = 0; k < 4; ++k)
    {
        ivec2 q = clamp(p0 + ivec2(k & 1, k >> 1), ivec2(0), psz - 1);
        vec2 rr = texelFetch(u_ExactPrevRange, q, 0).rg;
        bool mixedPrev = !(rr.x > 1e29 || rr.y <= rr.x * 1.02 + 0.02);
        bool match = mixedPrev && (fSky ? rr.y > 1e29 : (rr.y < 1e29 && abs(rr.y - pc.w) < 0.03 * pc.w + 0.02));
        vec4 h = texelFetch(u_FarHistPrev, q, 0);
        float dq = length(vec2(q) - pp);
        if (match && h.a > 0.5 && dq < best)
        {
            best = dq;
            res = h;
        }
    }
    return res;
}

// İki yüzeyli pikselin uzak yüzeyinin rengi (r: tam derinliğin en yakın / en uzak uzaklığı). Dönüş: 3x3'te örneği yoksa halkadan, tek yüzeyli
// geçmişten ya da saklı renk geçmişinden rengi (a 1), 3x3'te örneği varsa ya da bulunamadıysa a 0 (TAAU kendi grubunu kullanır).
// farHist: uzak yüzey renk geçmişinin bu karedeki değeri (352)
vec4 FarSurfaceColor(vec2 r, out vec4 farHist)
{
    farHist = vec4(0.0);
    float dN = r.x, dF = r.y;
    bool fSky = dF > 1e29;
    vec2 inSize = 1.0 / u_InTexel;
    ivec2 inMax = ivec2(inSize) - 1;
    vec2 inPos = (v_UV + u_JitterUV) * inSize - 0.5;
    ivec2 base = ivec2(floor(inPos + 0.5));
    vec3 s = vec3(0.0);
    float ws = 0.0;
    for (int k = 0; k < 9; ++k)
    {
        ivec2 t = clamp(base + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), inMax);
        if (!OnSurface(t, dF, fSky, dN))
            continue;
        vec2 d = (vec2(t) - inPos) * (u_InTexel / u_OutTexel);
        float w = exp(-2.7 * dot(d, d));
        s += max(texelFetch(u_Current, t, 0).rgb, vec3(0.0)) * w;
        ws += w;
    }
    vec4 prevFar = FarHistoryAt(dF, fSky);
    if (ws > 0.0)
    {
        // 3x3'te örneklendi (TAAU kendi grubunu kullanır): saklanan renk önceki saklı renkle yarı yarıya (tek titreşimli örneğin gürültüsü)
        vec3 cf = s / ws;
        farHist = vec4(prevFar.a > 0.5 ? mix(prevFar.rgb, cf, 0.5) : cf, 1.0);
        return vec4(0.0);
    }
    vec4 f = FarColor(dN, dF, fSky, inPos, base, inMax);
    if (f.a > 0.5)
    {
        farHist = vec4(f.rgb, 1.0);
        return f;
    }
    if (prevFar.a > 0.5 && prevFar.a < 60.0)
    {
        farHist = vec4(prevFar.rgb, prevFar.a + 1.0);
        return vec4(prevFar.rgb, 1.0);
    }
    return vec4(0.0);
}
#endif
