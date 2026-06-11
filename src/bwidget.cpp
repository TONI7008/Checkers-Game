#include "bwidget.h"

#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QMoveEvent>
#include <QShowEvent>
#include <QTimer>
#include <QtConcurrent>

#include <cmath>
#include <random>
#include <vector>

// ─── blur + HSL primitives (pure functions — safe on any thread) ──────────────

namespace {

// ── HSL helpers ───────────────────────────────────────────────────────────────

static float hue2rgb(float p, float q, float t)
{
    if (t < 0.f) t += 1.f;
    if (t > 1.f) t -= 1.f;
    if (t < 1.f/6.f) return p + (q - p) * 6.f * t;
    if (t < 0.5f)    return q;
    if (t < 2.f/3.f) return p + (q - p) * (2.f/3.f - t) * 6.f;
    return p;
}

// Per-pixel HSL adjustment — ports lightBlur()/darkBlur() from Max Zeryck's
// Scriptable widget-blur script into C++.
// Applied BEFORE the blur so the diffusion spreads the pre-processed colours.
QImage applyHslAdjustment(QImage img, bool lightMode)
{
    if (img.format() != QImage::Format_ARGB32)
        img = img.convertToFormat(QImage::Format_ARGB32);

    const int w = img.width(), h = img.height();
    for (int y = 0; y < h; ++y) {
        QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const QRgb px = row[x];
            const int alpha = qAlpha(px);
            if (alpha == 0) continue;

            const float r = qRed(px)   / 255.f;
            const float g = qGreen(px) / 255.f;
            const float b = qBlue(px)  / 255.f;

            const float mn = std::min({r, g, b});
            const float mx = std::max({r, g, b});
            float hue = 0.f, sat = 0.f;
            float lum = (mx + mn) * 0.5f;

            if (mx > mn) {
                const float d = mx - mn;
                sat = (lum > 0.5f) ? d / (2.f - mx - mn) : d / (mx + mn);
                if      (mx == r) hue = (g - b) / d + (g < b ? 6.f : 0.f);
                else if (mx == g) hue = (b - r) / d + 2.f;
                else              hue = (r - g) / d + 4.f;
                hue /= 6.f;
            }

            if (lightMode) {
                float lumCalc = (lum > 0.f) ? (0.35f + 0.3f / lum) : 3.3f;
                lumCalc = qBound(1.f, lumCalc, 3.3f);
                lum = qMin(1.f, lum * lumCalc);
                sat = qMin(1.f, sat * (2.f * sat * lum) * 1.5f);
            } else {
                sat = qMin(1.f, sat * (1.f - lum) * 3.f);
            }

            float nr, ng, nb;
            if (sat < 1e-6f) {
                nr = ng = nb = lum;
            } else {
                const float q2 = (lum < 0.5f) ? lum*(1.f+sat) : lum+sat-lum*sat;
                const float p2 = 2.f * lum - q2;
                nr = hue2rgb(p2, q2, hue + 1.f/3.f);
                ng = hue2rgb(p2, q2, hue);
                nb = hue2rgb(p2, q2, hue - 1.f/3.f);
            }

            row[x] = qRgba(qBound(0, int(nr*255.f+.5f), 255),
                           qBound(0, int(ng*255.f+.5f), 255),
                           qBound(0, int(nb*255.f+.5f), 255),
                           alpha);
        }
    }
    return img;
}

// ── Gaussian blur ─────────────────────────────────────────────────────────────

std::vector<qreal> gaussianKernel(qreal sigma)
{
    const int r = qMax(1, int(std::ceil(sigma * 3.0)));
    std::vector<qreal> k(2*r+1);
    qreal sum = 0;
    for (int i = -r; i <= r; ++i) { k[i+r] = std::exp(-(i*i)/(2*sigma*sigma)); sum += k[i+r]; }
    for (qreal &w : k) w /= sum;
    return k;
}

QImage separableGaussianBlur(const QImage &source, qreal sigma)
{
    if (sigma <= 0.0) return source;
    const QImage src = source.format() == QImage::Format_ARGB32_Premultiplied
                       ? source : source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = src.width(), h = src.height();
    if (!w || !h) return src;
    const auto k = gaussianKernel(sigma);
    const int r = int(k.size()/2);
    const QRgb *sb = reinterpret_cast<const QRgb*>(src.constBits());

    QImage horiz(w, h, QImage::Format_ARGB32_Premultiplied);
    QRgb *hb = reinterpret_cast<QRgb*>(horiz.bits());
    for (int y = 0; y < h; ++y) {
        const QRgb *row = sb + y*w; QRgb *out = hb + y*w;
        for (int x = 0; x < w; ++x) {
            qreal a=0,rv=0,g=0,b=0;
            for (int i=-r;i<=r;++i){const QRgb p=row[qBound(0,x+i,w-1)];const qreal wt=k[i+r];a+=wt*qAlpha(p);rv+=wt*qRed(p);g+=wt*qGreen(p);b+=wt*qBlue(p);}
            out[x]=qRgba(int(rv+.5),int(g+.5),int(b+.5),int(a+.5));
        }
    }
    QImage result(w, h, QImage::Format_ARGB32_Premultiplied);
    QRgb *rb = reinterpret_cast<QRgb*>(result.bits());
    for (int x = 0; x < w; ++x)
        for (int y = 0; y < h; ++y) {
            qreal a=0,rv=0,g=0,b=0;
            for (int i=-r;i<=r;++i){const QRgb p=hb[qBound(0,y+i,h-1)*w+x];const qreal wt=k[i+r];a+=wt*qAlpha(p);rv+=wt*qRed(p);g+=wt*qGreen(p);b+=wt*qBlue(p);}
            rb[y*w+x]=qRgba(int(rv+.5),int(g+.5),int(b+.5),int(a+.5));
        }
    return result;
}

// ── Box blur ──────────────────────────────────────────────────────────────────
// Simple uniform kernel via sliding-window running sum. O(n) regardless of radius.

static void boxRowH(const QRgb *src, QRgb *dst, int w, int radius)
{
    const int sz = 2*radius+1;
    int rs=0,gs=0,bs=0,as=0;
    for (int i=-radius;i<=radius;++i){const QRgb p=src[qBound(0,i,w-1)];rs+=qRed(p);gs+=qGreen(p);bs+=qBlue(p);as+=qAlpha(p);}
    for (int x=0;x<w;++x){
        dst[x]=qRgba(rs/sz,gs/sz,bs/sz,as/sz);
        const QRgb po=src[qBound(0,x-radius,  w-1)];
        const QRgb pi=src[qBound(0,x+radius+1,w-1)];
        rs+=qRed(pi)-qRed(po); gs+=qGreen(pi)-qGreen(po);
        bs+=qBlue(pi)-qBlue(po); as+=qAlpha(pi)-qAlpha(po);
    }
}

static void boxColV(const QRgb *src, QRgb *dst, int w, int h, int x, int radius)
{
    const int sz = 2*radius+1;
    int rs=0,gs=0,bs=0,as=0;
    for (int i=-radius;i<=radius;++i){const QRgb p=src[qBound(0,i,h-1)*w+x];rs+=qRed(p);gs+=qGreen(p);bs+=qBlue(p);as+=qAlpha(p);}
    for (int y=0;y<h;++y){
        dst[y*w+x]=qRgba(rs/sz,gs/sz,bs/sz,as/sz);
        const QRgb po=src[qBound(0,y-radius,  h-1)*w+x];
        const QRgb pi=src[qBound(0,y+radius+1,h-1)*w+x];
        rs+=qRed(pi)-qRed(po); gs+=qGreen(pi)-qGreen(po);
        bs+=qBlue(pi)-qBlue(po); as+=qAlpha(pi)-qAlpha(po);
    }
}

QImage boxBlur(const QImage &src, int radius)
{
    const QImage s = src.format()==QImage::Format_ARGB32 ? src
                     : src.convertToFormat(QImage::Format_ARGB32);
    const int w=s.width(), h=s.height();
    const QRgb *sb = reinterpret_cast<const QRgb*>(s.constBits());

    QImage horiz(w, h, QImage::Format_ARGB32);
    QRgb *hb = reinterpret_cast<QRgb*>(horiz.bits());
    for (int y=0;y<h;++y) boxRowH(sb+y*w, hb+y*w, w, radius);

    QImage result(w, h, QImage::Format_ARGB32);
    QRgb *rb = reinterpret_cast<QRgb*>(result.bits());
    for (int x=0;x<w;++x) boxColV(hb, rb, w, h, x, radius);
    return result;
}

// ── Stack blur ────────────────────────────────────────────────────────────────
// Two consecutive box-blur passes produce a tent (triangle) kernel — this is
// mathematically equivalent to the StackBlur algorithm by Mario Klingemann
// and the same kernel used in the Scriptable widget-blur script.

QImage stackBlur(const QImage &src, int radius)
{
    return boxBlur(boxBlur(src, radius), radius);
}

// ── Dual Kawase blur (KDE/KWin algorithm) ────────────────────────────────────
// Masaki Kawase, GDC 2003 — adopted by KWin in Plasma 5.15.
//
// Instead of a wide kernel at one scale, the algorithm builds a resolution
// pyramid: N downsample passes (each halving size with a 5-tap weighted kernel)
// followed by N upsample passes (4-tap). The iterative half-resolution chain
// lets high radii spread far with only a handful of samples per pixel per level.
//
// Downsample kernel (output at half-res):
//   center × 0.5  +  four bilinear corner samples × 0.125 each
// Upsample kernel (output at double-res):
//   four axis-aligned bilinear samples × 0.25 each
//
// Radius control: blurRadius → iterations via log2 curve (KDE default is ~4–5).

static QRgb bilinearSample(const QRgb *src, int w, int h, float fx, float fy)
{
    const int x0 = qBound(0, (int)fx, w-1);
    const int y0 = qBound(0, (int)fy, h-1);
    const int x1 = qBound(0, x0+1, w-1);
    const int y1 = qBound(0, y0+1, h-1);
    const float u = fx - x0, v = fy - y0;
    const float iu = 1.f-u, iv = 1.f-v;
    const QRgb p00=src[y0*w+x0], p10=src[y0*w+x1],
               p01=src[y1*w+x0], p11=src[y1*w+x1];
    return qRgba(
        qBound(0, int(iu*iv*qRed(p00)   + u*iv*qRed(p10)   + iu*v*qRed(p01)   + u*v*qRed(p11)   + .5f), 255),
        qBound(0, int(iu*iv*qGreen(p00) + u*iv*qGreen(p10) + iu*v*qGreen(p01) + u*v*qGreen(p11) + .5f), 255),
        qBound(0, int(iu*iv*qBlue(p00)  + u*iv*qBlue(p10)  + iu*v*qBlue(p01)  + u*v*qBlue(p11)  + .5f), 255),
        qBound(0, int(iu*iv*qAlpha(p00) + u*iv*qAlpha(p10) + iu*v*qAlpha(p01) + u*v*qAlpha(p11) + .5f), 255));
}

static QImage kawaseDownsample(const QImage &src)
{
    const QImage s = src.format()==QImage::Format_ARGB32 ? src
                     : src.convertToFormat(QImage::Format_ARGB32);
    const int sw=s.width(), sh=s.height();
    const int dw=qMax(1,sw/2), dh=qMax(1,sh/2);
    const QRgb *sb=reinterpret_cast<const QRgb*>(s.constBits());
    QImage dst(dw, dh, QImage::Format_ARGB32);
    QRgb *db=reinterpret_cast<QRgb*>(dst.bits());
    for (int y=0; y<dh; ++y)
        for (int x=0; x<dw; ++x) {
            const float cx=x*2.f+0.5f, cy=y*2.f+0.5f;
            const QRgb c  = bilinearSample(sb,sw,sh, cx,     cy);
            const QRgb tl = bilinearSample(sb,sw,sh, cx-1.f, cy-1.f);
            const QRgb tr = bilinearSample(sb,sw,sh, cx+1.f, cy-1.f);
            const QRgb bl = bilinearSample(sb,sw,sh, cx-1.f, cy+1.f);
            const QRgb br = bilinearSample(sb,sw,sh, cx+1.f, cy+1.f);
            db[y*dw+x] = qRgba(
                qBound(0, int((qRed(c)*4   + qRed(tl)  +qRed(tr)  +qRed(bl)  +qRed(br))  /8.f+.5f), 255),
                qBound(0, int((qGreen(c)*4 + qGreen(tl)+qGreen(tr)+qGreen(bl)+qGreen(br))/8.f+.5f), 255),
                qBound(0, int((qBlue(c)*4  + qBlue(tl) +qBlue(tr) +qBlue(bl) +qBlue(br)) /8.f+.5f), 255),
                qBound(0, int((qAlpha(c)*4 + qAlpha(tl)+qAlpha(tr)+qAlpha(bl)+qAlpha(br))/8.f+.5f), 255));
        }
    return dst;
}

static QImage kawaseUpsample(const QImage &src, const QSize &dstSize)
{
    const QImage s = src.format()==QImage::Format_ARGB32 ? src
                     : src.convertToFormat(QImage::Format_ARGB32);
    const int sw=s.width(), sh=s.height();
    const int dw=dstSize.width(), dh=dstSize.height();
    const QRgb *sb=reinterpret_cast<const QRgb*>(s.constBits());
    QImage dst(dw, dh, QImage::Format_ARGB32);
    QRgb *db=reinterpret_cast<QRgb*>(dst.bits());
    for (int y=0; y<dh; ++y)
        for (int x=0; x<dw; ++x) {
            const float cx=(x+.5f)*sw/dw-.5f, cy=(y+.5f)*sh/dh-.5f;
            const QRgb l=bilinearSample(sb,sw,sh, cx-.5f, cy);
            const QRgb r=bilinearSample(sb,sw,sh, cx+.5f, cy);
            const QRgb u=bilinearSample(sb,sw,sh, cx,     cy-.5f);
            const QRgb d=bilinearSample(sb,sw,sh, cx,     cy+.5f);
            db[y*dw+x] = qRgba(
                qBound(0, int((qRed(l)  +qRed(r)  +qRed(u)  +qRed(d))  /4.f+.5f), 255),
                qBound(0, int((qGreen(l)+qGreen(r)+qGreen(u)+qGreen(d))/4.f+.5f), 255),
                qBound(0, int((qBlue(l) +qBlue(r) +qBlue(u) +qBlue(d)) /4.f+.5f), 255),
                qBound(0, int((qAlpha(l)+qAlpha(r)+qAlpha(u)+qAlpha(d))/4.f+.5f), 255));
        }
    return dst;
}

static QImage dualKawaseBlur(const QImage &src, int iterations)
{
    if (iterations <= 0) return src;
    // Build mip pyramid.
    std::vector<QSize> sizes;
    sizes.reserve(iterations + 1);
    sizes.push_back(src.size());
    QImage cur = src;
    for (int i=0; i<iterations; ++i) {
        cur = kawaseDownsample(cur);
        sizes.push_back(cur.size());
    }
    // Reconstruct.
    for (int i=iterations-1; i>=0; --i)
        cur = kawaseUpsample(cur, sizes[i]);
    return cur;
}

// ── Lens blur ─────────────────────────────────────────────────────────────────
// Circular disk (flat) kernel — simulates a perfect circular camera aperture.
// Produces hard-edged bokeh rings instead of the smooth Gaussian falloff.
// Non-separable: O(n * π*r²). Fast enough since it runs on the downscaled image.

QImage lensBlur(const QImage &src, int radius)
{
    const QImage s = src.format()==QImage::Format_ARGB32 ? src
                     : src.convertToFormat(QImage::Format_ARGB32);
    const int w=s.width(), h=s.height();

    std::vector<std::pair<int,int>> disk;
    disk.reserve(int(M_PI * radius * radius));
    for (int dy=-radius;dy<=radius;++dy)
        for (int dx=-radius;dx<=radius;++dx)
            if (dx*dx+dy*dy <= radius*radius)
                disk.emplace_back(dx, dy);
    if (disk.empty()) return s;

    const float inv = 1.f / float(disk.size());
    const QRgb *sb = reinterpret_cast<const QRgb*>(s.constBits());
    QImage result(w, h, QImage::Format_ARGB32);
    QRgb *rb = reinterpret_cast<QRgb*>(result.bits());

    for (int y=0;y<h;++y)
        for (int x=0;x<w;++x) {
            float rv=0,g=0,b=0,a=0;
            for (auto [dx,dy] : disk) {
                const QRgb p = sb[qBound(0,y+dy,h-1)*w + qBound(0,x+dx,w-1)];
                rv+=qRed(p); g+=qGreen(p); b+=qBlue(p); a+=qAlpha(p);
            }
            rb[y*w+x]=qRgba(int(rv*inv+.5f),int(g*inv+.5f),
                             int(b*inv+.5f), int(a*inv+.5f));
        }
    return result;
}

// ── Refraction warp ───────────────────────────────────────────────────────────
// Applied to the source image BEFORE downscale + blur so the distortion is
// correctly diffused into the frosted-glass effect, not stamped on top.
//
// Algorithm: radial lens distortion.
//   strength > 0 → pincushion / concave glass (pixels pushed outward)
//   strength < 0 → barrel / convex glass / bulge (pixels pulled inward)
//
// Formula: r_src = r * (1 + strength * r²)
//   Output pixel at normalised radius r samples the source at radius r_src.
//   Coordinates are normalised by the half-diagonal so the effect is uniform
//   regardless of aspect ratio.

static QImage applyRefraction(const QImage &src, float strength)
{
    if (std::abs(strength) < 1e-4f) return src;
    const QImage s = src.format()==QImage::Format_ARGB32 ? src
                     : src.convertToFormat(QImage::Format_ARGB32);
    const int w = s.width(), h = s.height();
    const QRgb *sb = reinterpret_cast<const QRgb*>(s.constBits());
    QImage dst(w, h, QImage::Format_ARGB32);
    QRgb *db = reinterpret_cast<QRgb*>(dst.bits());

    const float cx = w * 0.5f, cy = h * 0.5f;
    // Normalise by half-diagonal so corners reach r≈1.
    const float invR = 1.f / std::sqrt(cx*cx + cy*cy);

    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float nx = (x - cx) * invR;
            const float ny = (y - cy) * invR;
            const float r  = std::sqrt(nx*nx + ny*ny);
            // rSrc: where in the source image this output pixel samples from.
            const float rSrc = (r > 1e-6f) ? r * (1.f + strength * r * r) : r;
            const float scale = (r > 1e-6f) ? rSrc / r : 1.f;
            db[y*w+x] = bilinearSample(sb, w, h,
                                        nx * scale / invR + cx,
                                        ny * scale / invR + cy);
        }
    return dst;
}

// ── Full frosted-glass pipeline ───────────────────────────────────────────────
//
//  1. Refraction warp — radial lens distortion (optional, before downscale)
//  2. Downscale 0.2×  — fine detail gone, huge speed gain
//  3. HSL adjust      — lightBlur / darkBlur pre-processing (optional)
//  4. Chosen blur     — Gaussian / Stack / Box / Lens / Kawase
//  5. Upscale         — smooth bicubic upscale adds further softening
//
// No Qt widget calls — safe to run on a QtConcurrent background thread.

QImage computeBlur(QImage source, int blurRadius,
                   bool lightMode, bool hslEnabled,
                   bWidget::BlurMode blurMode,
                   bWidget::RefractionMode refractionMode, qreal refractionLevel)
{
    if (source.isNull() || blurRadius <= 0) return source;

    // Refraction: warp source coordinates before any downscale so the distortion
    // is baked into what gets blurred (not added as a sharp post-process).
    if (refractionMode != bWidget::RefractionMode::None && refractionLevel > 1e-4) {
        // strength sign: Concave → positive (pincushion), Convex → negative (barrel).
        const float sign = (refractionMode == bWidget::RefractionMode::Concave) ? 1.f : -1.f;
        source = applyRefraction(source, sign * float(refractionLevel) * 1.5f);
    }

    // Dual Kawase builds its own mip pyramid — use a moderate pre-downscale
    // (0.4× instead of 0.2×) so the pyramid has meaningful levels to work with.
    if (blurMode == bWidget::BlurMode::Kawase) {
        constexpr qreal kScale = 0.4;
        const QSize sz = (QSizeF(source.size()) * kScale).toSize().expandedTo(QSize(2, 2));
        const QImage scaled = source.scaled(sz, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        const QImage adjusted = hslEnabled ? applyHslAdjustment(scaled, lightMode) : scaled;
        // Map blurRadius to pyramid depth: log2 curve, clamped 2–5 (KDE default ~4).
        const int iterations = qBound(2, int(std::log2f(blurRadius / 10.f + 2.f) + .5f), 5);
        const QImage blurred = dualKawaseBlur(adjusted, iterations);
        return blurred.scaled(source.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }

    constexpr qreal downscale = 0.2;
    const QSize shrunkSize =
        (QSizeF(source.size()) * downscale).toSize().expandedTo(QSize(2, 2));

    const QImage shrunk =
        source.scaled(shrunkSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

    const QImage adjusted = hslEnabled ? applyHslAdjustment(shrunk, lightMode) : shrunk;

    const int smallRadius = qMax(1, qRound(blurRadius * downscale));

    QImage blurred;
    switch (blurMode) {
    case bWidget::BlurMode::Stack:
        blurred = stackBlur(adjusted, smallRadius);
        break;
    case bWidget::BlurMode::Box:
        blurred = boxBlur(adjusted, smallRadius);
        break;
    case bWidget::BlurMode::Lens:
        blurred = lensBlur(adjusted, smallRadius);
        break;
    default: {   // Gaussian
        const qreal sigma = qMax<qreal>(0.6, smallRadius / 3.0);
        blurred = separableGaussianBlur(
            adjusted.convertToFormat(QImage::Format_ARGB32_Premultiplied), sigma);
        break;
    }
    }

    return blurred.scaled(source.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

} // namespace

// ─── bWidget ──────────────────────────────────────────────────────────────────

bWidget::bWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_NoSystemBackground);

    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setSingleShot(true);
    m_refreshTimer->setInterval(50);
    connect(m_refreshTimer, &QTimer::timeout, this, &bWidget::refreshBackground);

    connect(&m_blurWatcher, &QFutureWatcher<QImage>::finished, this, [this] {
        if (m_blurWatcher.isCanceled()) return;
        QImage result = m_blurWatcher.result();
        result.setDevicePixelRatio(m_pendingDpr);
        m_background = QPixmap::fromImage(result);
        update();
        if (m_blurPending) { m_blurPending = false; refreshBackground(); }
    });
}

// ─── setters ──────────────────────────────────────────────────────────────────

void bWidget::setBlurRadius(int radius)
{
    radius = qMax(0, radius);
    if (m_blurRadius == radius) return;
    m_blurRadius = radius;
    scheduleRefresh();
}

void bWidget::setTintColor(const QColor &color)
{
    if (m_tintColor == color) return;
    m_tintColor = color;
    update();
}

void bWidget::setTranslucency(qreal amount)
{
    amount = qBound<qreal>(0.0, amount, 1.0);
    if (qFuzzyCompare(m_translucency, amount)) return;
    m_translucency = amount;
    update();
}

void bWidget::setCornerRadius(int radius)
{
    radius = qMax(0, radius);
    if (m_cornerRadius == radius) return;
    m_cornerRadius = radius;
    update();
}

void bWidget::setTheme(Theme theme)
{
    if (m_theme == theme) return;
    m_theme = theme;
    m_tintColor = (theme == Theme::Light) ? QColor(255, 255, 255, 102)
                                          : QColor(55,  55,  55,  102);
    scheduleRefresh();
}

void bWidget::setHslEnabled(bool enabled)
{
    if (m_hslEnabled == enabled) return;
    m_hslEnabled = enabled;
    scheduleRefresh();
}

void bWidget::setBlurMode(BlurMode mode)
{
    if (m_blurMode == mode) return;
    m_blurMode = mode;
    scheduleRefresh();
}

void bWidget::setCornerStyle(CornerStyle style)
{
    if (m_cornerStyle == style) return;
    m_cornerStyle = style;
    update();
}

void bWidget::setBorderColor(const QColor &color)
{
    if (m_borderColor == color) return;
    m_borderColor = color;
    update();
}

void bWidget::setBorder(bool enabled)
{
    if (m_enableBorder == enabled) return;
    m_enableBorder = enabled;
    update();
}

void bWidget::setRefractionMode(RefractionMode mode)
{
    if (m_refractionMode == mode) return;
    m_refractionMode = mode;
    scheduleRefresh();
}

void bWidget::setRefractionLevel(qreal level)
{
    level = qBound(0.0, level, 1.0);
    if (qFuzzyCompare(m_refractionLevel, level)) return;
    m_refractionLevel = level;
    scheduleRefresh();
}

void bWidget::setNoiseLevel(qreal level)
{
    level = qBound(0.0, level, 1.0);
    if (qFuzzyCompare(m_noiseLevel, level)) return;
    m_noiseLevel = level;
    update();
}

void bWidget::regenerateNoise()
{
    if (size().isEmpty()) { m_noiseTexture = {}; return; }

    // Generate at physical pixel resolution so grain is 1 px even at HiDPI.
    const qreal dpr = devicePixelRatioF();
    const QSize pxSize = (QSizeF(size()) * dpr).toSize();

    QImage tex(pxSize, QImage::Format_ARGB32);
    // Fixed seed → the pattern is stable (doesn't flicker on every repaint).
    std::mt19937 rng(0xFACED);
    for (int y = 0; y < pxSize.height(); ++y) {
        QRgb *row = reinterpret_cast<QRgb*>(tex.scanLine(y));
        for (int x = 0; x < pxSize.width(); ++x) {
            const int v = static_cast<int>(rng() & 0xFFu);
            row[x] = qRgba(v, v, v, 255);
        }
    }
    tex.setDevicePixelRatio(dpr);
    m_noiseTexture = tex;
}

// ─── clip path (ported from TWidget::paintEvent switch) ──────────────────────

QPainterPath bWidget::buildClipPath() const
{
    const QRect r   = rect();
    const int   rad = m_cornerRadius;
    QPainterPath path;

    switch (m_cornerStyle) {
    case CornerStyle::TopOnly:
        path.moveTo(r.bottomLeft());
        path.lineTo(r.topLeft() + QPoint(0, rad));
        path.arcTo(QRect(r.topLeft(), QSize(2*rad, 2*rad)), 180, -90);
        path.lineTo(r.topRight() - QPoint(rad, 0));
        path.arcTo(QRect(r.topRight() - QPoint(2*rad, 0), QSize(2*rad, 2*rad)), 90, -90);
        path.lineTo(r.bottomRight());
        path.lineTo(r.bottomLeft());
        break;

    case CornerStyle::BottomOnly:
        path.moveTo(r.topLeft());
        path.lineTo(r.bottomLeft() - QPoint(0, rad));
        path.arcTo(QRect(r.bottomLeft() - QPoint(0, 2*rad), QSize(2*rad, 2*rad)), 180, 90);
        path.lineTo(r.bottomRight() - QPoint(rad, 0));
        path.arcTo(QRect(r.bottomRight() - QPoint(2*rad, 2*rad), QSize(2*rad, 2*rad)), 270, 90);
        path.lineTo(r.topRight());
        path.lineTo(r.topLeft());
        break;

    case CornerStyle::LeftOnly:
        path.moveTo(r.topRight());
        path.lineTo(r.topLeft() + QPoint(rad, 0));
        path.arcTo(QRect(r.topLeft(), QSize(2*rad, 2*rad)), 90, 90);
        path.lineTo(r.bottomLeft() - QPoint(0, rad));
        path.arcTo(QRect(r.bottomLeft() - QPoint(0, 2*rad), QSize(2*rad, 2*rad)), 180, 90);
        path.lineTo(r.bottomRight());
        path.lineTo(r.topRight());
        break;

    case CornerStyle::RightOnly:
        path.moveTo(r.topLeft());
        path.lineTo(r.topRight() - QPoint(rad, 0));
        path.arcTo(QRect(r.topRight() - QPoint(2*rad, 0), QSize(2*rad, 2*rad)), 90, -90);
        path.lineTo(r.bottomRight() - QPoint(0, rad));
        path.arcTo(QRect(r.bottomRight() - QPoint(2*rad, 2*rad), QSize(2*rad, 2*rad)), 0, -90);
        path.lineTo(r.bottomLeft());
        path.lineTo(r.topLeft());
        break;

    case CornerStyle::BottomLeft:
        path.moveTo(r.topRight());
        path.lineTo(r.topLeft());
        path.lineTo(r.bottomLeft() - QPoint(0, rad));
        path.arcTo(QRect(r.bottomLeft() - QPoint(0, 2*rad), QSize(2*rad, 2*rad)), 180, 90);
        path.lineTo(r.bottomRight());
        path.lineTo(r.topRight());
        break;

    case CornerStyle::BottomRight:
        path.moveTo(r.topLeft());
        path.lineTo(r.topRight());
        path.lineTo(r.bottomRight() - QPoint(0, rad));
        path.arcTo(QRect(r.bottomRight() - QPoint(2*rad, 2*rad), QSize(2*rad, 2*rad)), 0, -90);
        path.lineTo(r.bottomLeft());
        path.lineTo(r.topLeft());
        break;

    case CornerStyle::None:
        path.addRect(r);
        break;

    case CornerStyle::Default:
    default:
        path.addRoundedRect(r, rad, rad);
        break;
    }
    return path;
}

// ─── scheduling ───────────────────────────────────────────────────────────────

void bWidget::scheduleRefresh()
{
    // Throttle, pas debounce : pendant un mouvement continu (animation de
    // géométrie), les moveEvent arrivent plus vite que l'intervalle du timer.
    // Le redémarrer à chaque événement repousserait le rafraîchissement
    // jusqu'à la fin du mouvement — le flou ne suivrait pas l'animation.
    if (m_refreshTimer && !m_refreshTimer->isActive()) m_refreshTimer->start();
}

// ─── grab + async blur ────────────────────────────────────────────────────────

QPixmap bWidget::grabBehind() const
{
    QWidget *src = parentWidget();
    if (!src) return {};   // requires a parent widget; no standalone use

    auto *self = const_cast<bWidget *>(this);
    const bool vis = self->isVisible();
    const QRect region(mapTo(src, QPoint(0, 0)), size());
    // m_inGrab : le setVisible(true) ci-dessous déclenche showEvent ;
    // sans ce garde-fou, showEvent → scheduleRefresh → grabBehind → boucle infinie
    // de hide/show qui annule les clics sur les widgets enfants.
    self->m_inGrab = true;
    if (vis) self->setVisible(false);
    const QPixmap grabbed = src->grab(region);
    if (vis) self->setVisible(true);
    self->m_inGrab = false;
    return grabbed;
}

void bWidget::refreshBackground()
{
    if (!isVisible() || size().isEmpty()) return;
    if (m_blurWatcher.isRunning()) { m_blurPending = true; return; }
    m_blurPending = false;

    const QPixmap grabbed = grabBehind();
    if (grabbed.isNull()) { m_background = {}; update(); return; }

    const QImage source =
        grabbed.toImage().convertToFormat(QImage::Format_ARGB32).copy();
    m_pendingDpr = grabbed.devicePixelRatio();

    // Capture everything by value — no `this` access from the background thread.
    const int            blurRadius      = m_blurRadius;
    const bool           lightMode       = (m_theme == Theme::Light);
    const bool           hslEnabled      = m_hslEnabled;
    const BlurMode       blurMode        = m_blurMode;
    const RefractionMode refractionMode  = m_refractionMode;
    const qreal          refractionLevel = m_refractionLevel;

    m_blurWatcher.setFuture(
        QtConcurrent::run([source, blurRadius, lightMode, hslEnabled,
                           blurMode, refractionMode, refractionLevel]() -> QImage {
            return computeBlur(source, blurRadius, lightMode, hslEnabled,
                               blurMode, refractionMode, refractionLevel);
        })
    );
}

// ─── paint ────────────────────────────────────────────────────────────────────

void bWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QPainterPath clip = buildClipPath();
    painter.setClipPath(clip);

    if (!m_background.isNull())
        painter.drawPixmap(rect(), m_background);
    else
        painter.fillRect(rect(), m_tintColor.darker(150));

    const qreal frost = 1.0 - m_translucency;

    if (m_theme == Theme::Dark) {
        painter.setCompositionMode(QPainter::CompositionMode_HardLight);
        painter.fillPath(clip, QColor(55,55,55, qRound(51  * frost)));
        painter.setCompositionMode(QPainter::CompositionMode_SoftLight);
        painter.fillPath(clip, QColor(55,55,55, qRound(255 * frost)));
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }

    // Noise grain — simulates the microscopic surface texture of real frosted glass.
    // Drawn with Overlay blend: brightens bright areas, darkens dark areas.
    // Uses a fixed-seed grayscale texture so the grain is stable (no flickering).
    if (m_noiseLevel > 1e-4 && !m_noiseTexture.isNull()) {
        painter.setCompositionMode(QPainter::CompositionMode_Overlay);
        painter.setOpacity(m_noiseLevel);
        painter.drawImage(rect(), m_noiseTexture);
        painter.setOpacity(1.0);
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }

    QColor tint = m_tintColor;
    tint.setAlphaF(tint.alphaF() * frost);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    painter.fillPath(clip, tint);

    painter.setClipping(false);
    painter.setBrush(Qt::NoBrush);
    if (m_enableBorder && m_borderColor.alpha() > 0) {
        QPen pen(m_borderColor, 1);
        pen.setJoinStyle(Qt::MiterJoin);
        pen.setCapStyle(Qt::RoundCap);
        painter.setPen(pen);
        painter.drawPath(clip);
    }
}

// ─── events ───────────────────────────────────────────────────────────────────

void bWidget::moveEvent(QMoveEvent *e)    { QWidget::moveEvent(e);   scheduleRefresh(); }

void bWidget::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    if (m_inGrab) return; // re-show interne pendant grabBehind(), pas un vrai show
    if (m_noiseTexture.isNull()) regenerateNoise();
    scheduleRefresh();
}

void bWidget::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    regenerateNoise();
    scheduleRefresh();
    emit resizing();
}

void bWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::RightButton)
        emit rightClicked(event->pos());
    else if (event->button() == Qt::LeftButton)
        emit clicked(event->position());
    QWidget::mousePressEvent(event);
}

void bWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
        emit doubleClicked(event->pos());
    QWidget::mouseDoubleClickEvent(event);
}
