#include "StatChart.h"

#include <algorithm>
#include <cmath>

#include <QHelpEvent>
#include <QPainter>
#include <QToolTip>

// The sizes of MyGraph of TortoiseGit, in pixels.
static constexpr int GAP = 6;
static constexpr int TICK = 4;
static constexpr int LEGEND_COLOR_BAR = 50;       // the legend is as wide as its longest name and this
static constexpr int MIN_FONT = 70;               // the smallest font: 7 points
static constexpr int LEGEND_MIN_GRAPH_WIDTH = 300;
static constexpr double SPACE_USED = 0.85;        // the part of a unit that the bars and the pies fill
static constexpr int MAX_MARKER_UNITS = 40;       // the line markers have tooltips up to this number of units

// A font of MyGraph: Arial, the size in tenths of a point, at least 7 points.
static QFont ChartFont(int nTenths)
{
    QFont font(QStringLiteral("Arial"));
    font.setPointSizeF(std::max(nTenths, MIN_FONT) / 10.0);
    return font;
}

// The integer HLS to RGB conversion of Windows (values from 0 to 240) that MyGraph uses for the author colours.
static int HueToRgb(int nM1, int nM2, int nHue)
{
    if ( nHue > 240 )
    {
        nHue -= 240;
    }
    if ( nHue < 0 )
    {
        return nM1;
    }
    if ( nHue < 40 )
    {
        return nM1 + ((nM2 - nM1) * nHue + 20) / 40;
    }
    if ( nHue < 120 )
    {
        return nM2;
    }
    if ( nHue < 160 )
    {
        return nM1 + ((nM2 - nM1) * (160 - nHue) + 20) / 40;
    }
    return nM1;
}

static QColor HlsColor(int nHue, int nLightness, int nSaturation)
{
    const int nM2 = nLightness <= 120 ? (nLightness * (240 + nSaturation) + 120) / 240
                                      : nLightness + nSaturation - (nLightness * nSaturation + 120) / 240;
    const int nM1 = 2 * nLightness - nM2;
    auto channel = [nM1, nM2](int nHue) { return (HueToRgb(nM1, nM2, nHue) * 255 + 120) / 240; };
    return QColor(channel(nHue + 80), channel(nHue), channel(nHue - 80));
}

CStatChart::CStatChart(QWidget &parent)
    : QWidget(&parent)
{
    setMinimumSize(400, 250);
}

void CStatChart::SetChart(const QString &sTitle, const QString &sXTitle, const QString &sYTitle, const QStringList &units,
                          const QList<CChartSeries> &series, EChartStyle nStyle)
{
    m_sTitle = sTitle;
    m_sXTitle = sXTitle;
    m_sYTitle = sYTitle;
    m_units = units;
    m_series = series;
    m_nStyle = nStyle;
    update();
}

// The colours of MyGraph: the hue goes once round the colour circle, a dark and a light colour in turn.
QColor CStatChart::SeriesColor(qsizetype nSeries) const
{
    const int i = int(nSeries);
    const int nHue = 240 / int(m_series.size()) * i;
    return i % 2 == 0 ? HlsColor(nHue, 120, 180 + 30 * (i % 3)) : HlsColor(nHue, 180, 180);
}

double CStatChart::UnitTotal(qsizetype nUnit) const
{
    double dTotal = 0;
    for (const CChartSeries &series : m_series)
    {
        dTotal += series.m_values[nUnit];
    }
    return dTotal;
}

QString CStatChart::TipText(const QString &sName, double dValue, double dTotal) const
{
    return QStringLiteral("%1: %2 %3 (%4%)").arg(sName).arg(std::llround(dValue)).arg(m_sYTitle).arg(dTotal > 0 ? int(dValue * 100 / dTotal) : 0);
}

bool CStatChart::event(QEvent *pEvent)
{
    if ( pEvent->type() != QEvent::ToolTip )
    {
        return QWidget::event(pEvent);
    }
    const auto *pHelp = static_cast<QHelpEvent *>(pEvent);
    const QPoint pos = pHelp->pos();
    QString sTip;
    if ( m_legendRect.contains(pos) )
    {
        sTip = tr("Legend");
    }
    else if ( m_titleRect.contains(pos) )
    {
        sTip = tr("Title");
    }
    else if ( m_averageRect.contains(pos) )
    {
        sTip = m_sAverageTip;
    }
    else
    {
        QStringList tips;
        for (const auto &[path, sText] : std::as_const(m_regions))
        {
            if ( path.contains(pos) )
            {
                tips << sText;
            }
        }
        sTip = tips.join(QStringLiteral(", "));
    }
    if ( sTip.isEmpty() )
    {
        QToolTip::hideText();
        pEvent->ignore();
        return true;
    }
    QToolTip::showText(pHelp->globalPos(), sTip, this);
    return true;
}

void CStatChart::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), palette().color(QPalette::Base));
    m_titleRect = QRect();
    m_legendRect = QRect();
    m_regions.clear();
    m_averageRect = QRect();
    // An empty log has no authors: MyGraph draws nothing.
    if ( m_series.isEmpty() || m_units.isEmpty() )
    {
        return;
    }
    painter.setPen(palette().color(QPalette::Text));
    painter.setFont(ChartFont((width() - 2 * GAP) / 5));
    m_titleRect = QRect(GAP, GAP, width() - 2 * GAP, painter.fontMetrics().height());
    painter.drawText(m_titleRect, int(Qt::AlignHCenter | Qt::AlignTop), m_sTitle);
    const int nTitleBottom = GAP + m_titleRect.height();
    const int nLegendWidth = PaintLegend(painter);
    if ( m_nStyle == EChartStyle::Pie )
    {
        PaintPies(painter, nTitleBottom, nLegendWidth);
        return;
    }
    PaintAxesAndData(painter, nTitleBottom, nLegendWidth);
}

int CStatChart::PaintLegend(QPainter &painter)
{
    const int nGraphWidth = width() - 2 * GAP;
    const int nGraphHeight = height() - 2 * GAP;
    if ( nGraphWidth <= LEGEND_MIN_GRAPH_WIDTH )
    {
        return 0;
    }
    const int nCount = int(m_series.size());
    // A smaller font for many authors, so that more of them fit.
    const int nTenths = std::max(nGraphHeight / 8, MIN_FONT);
    const int nFitTenths = std::clamp(nTenths * ((nGraphHeight - 2 * GAP) / nCount) / QFontInfo(ChartFont(nTenths)).pixelSize(), MIN_FONT, nTenths);
    const QFont font = ChartFont(nFitTenths);
    const int nRowHeight = QFontInfo(font).pixelSize();
    int nShown = (nGraphHeight - 2 * GAP) / nRowHeight - 1;
    if ( nShown == nCount - 1 )
    {
        nShown = nCount;
    }
    nShown = std::min(nShown, nCount);
    // A legend too low for "..." and the last author.
    if ( nShown < 2 && nShown < nCount )
    {
        return 0;
    }
    // The series of each row, -1 for "...": when not all authors fit, the last row shows the last author or "Others".
    QList<int> rows;
    for (int i = 0; i < (nShown < nCount ? nShown - 2 : nCount); ++i)
    {
        rows << i;
    }
    if ( nShown < nCount )
    {
        rows << -1 << nCount - 1;
    }

    // As in MyGraph: the width of the name with the most characters.
    QString sLongest;
    for (const CChartSeries &series : std::as_const(m_series))
    {
        sLongest = series.m_sName.size() > sLongest.size() ? series.m_sName : sLongest;
    }
    const int nNameWidth = QFontMetrics(font).horizontalAdvance(sLongest);
    const int nBoxWidth = nNameWidth + LEGEND_COLOR_BAR;
    const int nBoxHeight = 3 + int(rows.size()) * nRowHeight + 3;
    const int nRight = width() - 3 * GAP;
    m_legendRect = QRect(nRight - nBoxWidth, (nGraphHeight - nBoxHeight) / 2, nBoxWidth, nBoxHeight);
    const QColor textColor = palette().color(QPalette::Text);
    painter.setPen(textColor);
    painter.setBrush(palette().color(QPalette::Base));
    painter.drawRect(m_legendRect.adjusted(0, 0, -1, -1));
    painter.setFont(font);
    for (qsizetype r = 0; r < rows.size(); ++r)
    {
        const int nTop = m_legendRect.top() + 3 + int(r) * nRowHeight;
        const int nSeries = rows[r];
        painter.drawText(QRect(m_legendRect.left() + GAP, nTop, nNameWidth, nRowHeight), int(Qt::AlignLeft | Qt::AlignVCenter),
                         nSeries < 0 ? QStringLiteral("...") : m_series[nSeries].m_sName);
        if ( nSeries < 0 )
        {
            continue;
        }
        const QRect swatch(QPoint(m_legendRect.left() + GAP + nNameWidth + GAP, nTop + 1), QPoint(nRight - GAP, nTop + nRowHeight - 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(swatch.adjusted(0, 0, -1, -1));
        painter.fillRect(swatch.adjusted(1, 1, -1, -1), SeriesColor(nSeries));
    }
    return nBoxWidth;
}

// One pie for each unit with commits, as in MyGraph: the slices start at 9 o'clock and go counter-clockwise.
void CStatChart::PaintPies(QPainter &painter, int nTitleBottom, int nLegendWidth)
{
    const int nGraphHeight = height() - 2 * GAP;
    const QPoint origin(GAP, height() - 3 * GAP);
    const int nAxisHeight = nGraphHeight - nTitleBottom;
    const int nAvailable = width() - 4 * GAP - nLegendWidth - 2 * GAP;
    QList<qsizetype> units;
    for (qsizetype u = 0; u < m_units.size(); ++u)
    {
        if ( UnitTotal(u) > 0 )
        {
            units << u;
        }
    }
    // Only units without values: a graph of changed lines for revisions without changed lines.
    if ( units.isEmpty() )
    {
        return;
    }
    const int nCount = int(units.size());
    const int nSpace = std::min(nAvailable / nCount, nAxisHeight - 2 * GAP);
    // A window too small for the pies.
    if ( nSpace <= 0 )
    {
        return;
    }
    const int nLeft = origin.x() + GAP + (nAvailable - nSpace * nCount) / 2;
    const int nRadius = int(nSpace * SPACE_USED / 2);
    const int nCenterY = origin.y() - nAxisHeight / 2;
    const QColor textColor = painter.pen().color();
    painter.setFont(ChartFont(nGraphHeight / 6));
    const int nTextHeight = painter.fontMetrics().height();
    painter.setRenderHint(QPainter::Antialiasing);
    for (int n = 0; n < nCount; ++n)
    {
        const qsizetype nUnit = units[n];
        const int nCenterX = nLeft + nSpace * n + nSpace / 2;
        const QRectF circle(nCenterX - nRadius, nCenterY - nRadius, 2 * nRadius, 2 * nRadius);
        const double dTotal = UnitTotal(nUnit);
        double dStart = 180;
        for (qsizetype s = 0; s < m_series.size(); ++s)
        {
            const double dValue = m_series[s].m_values[nUnit];
            if ( dValue <= 0 )
            {
                continue;
            }
            const double dSpan = dValue / dTotal * 360;
            QPainterPath slice(circle.center());
            slice.arcTo(circle, dStart, dSpan);
            slice.closeSubpath();
            painter.setPen(textColor);
            painter.setBrush(SeriesColor(s));
            painter.drawPath(slice);
            m_regions.append({slice, TipText(m_series[s].m_sName, dValue, dTotal)});
            dStart += dSpan;
        }
        painter.setPen(textColor);
        painter.drawText(QRect(nCenterX - nSpace / 2, nCenterY + nRadius + GAP, nSpace, nTextHeight), int(Qt::AlignHCenter | Qt::AlignTop), m_units[nUnit]);
    }
    painter.drawText(QRect(nLeft, nCenterY + nRadius + 2 * GAP + nTextHeight, nSpace * nCount, nTextHeight), int(Qt::AlignHCenter | Qt::AlignTop), m_sXTitle);
}

void CStatChart::PaintAxesAndData(QPainter &painter, int nTitleBottom, int nLegendWidth)
{
    const int nGraphWidth = width() - 2 * GAP;
    const int nGraphHeight = height() - 2 * GAP;
    const bool bBar = m_nStyle == EChartStyle::Bar || m_nStyle == EChartStyle::BarStacked;
    const bool bStacked = m_nStyle == EChartStyle::BarStacked || m_nStyle == EChartStyle::LineStacked;
    const QColor textColor = painter.pen().color();

    // The bars leave out the units without values; the lines show all units.
    QList<qsizetype> units;
    double dMax = 0;
    for (qsizetype u = 0; u < m_units.size(); ++u)
    {
        const double dTotal = UnitTotal(u);
        if ( bBar && dTotal <= 0 )
        {
            continue;
        }
        units << u;
        for (const CChartSeries &series : std::as_const(m_series))
        {
            dMax = std::max(dMax, series.m_values[u]);
        }
        dMax = bStacked ? std::max(dMax, dTotal) : dMax;
    }
    const qint64 nMax = std::llround(dMax);

    const int nAxisTenths = std::max(nGraphHeight / 6, MIN_FONT);
    const QFont axisFont = ChartFont(nAxisTenths);
    const QFont tickFont = ChartFont(int(nAxisTenths * 0.8));
    const QFontMetrics tickMetrics(tickFont);
    const QPoint origin(GAP + nAxisTenths / 10 + 2 * GAP + tickMetrics.horizontalAdvance(QString::number(nMax)) + GAP + TICK,
                        height() - GAP - nAxisTenths / 10 - 2 * GAP - tickMetrics.height() - GAP - TICK);
    const int nAxisHeight = origin.y() - nTitleBottom - 2 * GAP;
    const int nAxisWidth = nGraphWidth - GAP - origin.x();
    const int nPlotWidth = nAxisWidth - nLegendWidth - 2 * GAP;
    // A window too small for a graph.
    if ( nAxisHeight <= 0 || nPlotWidth <= 0 )
    {
        return;
    }
    const double dScale = dMax > 0 ? dMax : 1;
    auto yOf = [&](double dValue) { return origin.y() - nAxisHeight * dValue / dScale; };

    painter.setPen(textColor);
    painter.drawLine(origin, QPoint(origin.x(), origin.y() - nAxisHeight));
    painter.drawLine(origin, QPoint(origin.x() + nPlotWidth, origin.y()));
    painter.setFont(axisFont);
    const int nAxisTextHeight = painter.fontMetrics().height();
    // The y title from the bottom to the top, at the left side.
    painter.save();
    painter.translate(GAP, nGraphHeight / 2);
    painter.rotate(-90);
    painter.drawText(QRect(-nGraphHeight / 2, 0, nGraphHeight, nAxisTextHeight), int(Qt::AlignHCenter | Qt::AlignTop), m_sYTitle);
    painter.restore();
    painter.drawText(QRect(origin.x(), height() - 2 * GAP - nAxisTextHeight, nAxisWidth, nAxisTextHeight), int(Qt::AlignHCenter | Qt::AlignTop), m_sXTitle);

    // The tick steps of MyGraph: 1, 2, 5, 10, 20, 50 ... The axis ends at the largest value.
    painter.setFont(tickFont);
    qint64 nStep = 1;
    while ( 50 * nStep <= nMax )
    {
        nStep *= 10;
    }
    if ( 25 * nStep <= nMax )
    {
        nStep *= 5;
    }
    if ( 10 * nStep <= nMax )
    {
        nStep *= 2;
    }
    for (qint64 nValue = nStep; nValue <= nMax; nValue += nStep)
    {
        const int nY = int(yOf(double(nValue)));
        painter.drawLine(origin.x() - TICK, nY, origin.x() + TICK, nY);
        painter.drawText(QRect(0, nY - tickMetrics.height() / 2, origin.x() - 10, tickMetrics.height()), int(Qt::AlignRight | Qt::AlignVCenter), QString::number(nValue));
    }

    const int nCount = int(units.size());
    // Only units without values: a graph of changed lines for revisions without changed lines.
    if ( nCount == 0 )
    {
        return;
    }
    const int nSlot = nPlotWidth / nCount;
    auto xOf = [&](int n) { return origin.x() + (n + 1) * nSlot - nSlot / 2; };
    for (int n = 0; n < nCount; ++n)
    {
        painter.drawLine(xOf(n), origin.y() - TICK, xOf(n), origin.y() + TICK);
        painter.drawText(QRect(xOf(n) - nSlot, origin.y() + 10, 2 * nSlot, tickMetrics.height()), int(Qt::AlignHCenter | Qt::AlignTop), m_units[units[n]]);
    }

    if ( bBar )
    {
        const double dSlot = double(nPlotWidth) / nCount;
        int nMostBars = 1;
        for (const qsizetype nUnit : std::as_const(units))
        {
            nMostBars = std::max(nMostBars, int(std::count_if(m_series.cbegin(), m_series.cend(), [nUnit](const CChartSeries &series) { return series.m_values[nUnit] > 0; })));
        }
        const double dBarWidth = bStacked ? dSlot * SPACE_USED : dSlot / nMostBars * (nCount > 1 ? SPACE_USED : 1.0);
        for (int n = 0; n < nCount; ++n)
        {
            const qsizetype nUnit = units[n];
            const double dTotal = UnitTotal(nUnit);
            const int nBars = int(std::count_if(m_series.cbegin(), m_series.cend(), [nUnit](const CChartSeries &series) { return series.m_values[nUnit] > 0; }));
            // The bars of a unit end at the right side of its slot, side by side or one on the other.
            const double dRight = origin.x() + (n + 1) * dSlot;
            double dLeft = bStacked ? dRight - dBarWidth : dRight - nBars * dBarWidth;
            double dBase = 0;
            for (qsizetype s = 0; s < m_series.size(); ++s)
            {
                const double dValue = m_series[s].m_values[nUnit];
                if ( dValue <= 0 )
                {
                    continue;
                }
                const QRectF bar(QPointF(dLeft, yOf(dBase + dValue)), QPointF(dLeft + dBarWidth, yOf(dBase)));
                painter.setPen(textColor);
                painter.setBrush(SeriesColor(s));
                painter.drawRect(bar);
                QPainterPath path;
                path.addRect(bar);
                m_regions.append({path, TipText(m_series[s].m_sName, dValue, dTotal)});
                if ( bStacked )
                {
                    dBase += dValue;
                }
                else
                {
                    dLeft += dBarWidth;
                }
            }
        }
    }
    else if ( bStacked )
    {
        // The areas of MyGraph, the first author at the bottom: the outline is a darker colour of the area and of the area below.
        QList<double> base(nCount, 0.0);
        QColor previous = SeriesColor(0);
        painter.setRenderHint(QPainter::Antialiasing);
        for (qsizetype s = 0; s < m_series.size(); ++s)
        {
            const QColor color = SeriesColor(s);
            QPolygonF area;
            for (int n = 0; n < nCount; ++n)
            {
                area << QPointF(nCount == 1 ? xOf(n) - 3 : xOf(n), yOf(base[n] + m_series[s].m_values[units[n]]));
            }
            if ( nCount == 1 )
            {
                area << QPointF(xOf(0) + 3, area.first().y());
            }
            for (int n = nCount - 1; n >= 0; --n)
            {
                area << QPointF(nCount == 1 ? xOf(n) + 3 : xOf(n), yOf(base[n]));
            }
            if ( nCount == 1 )
            {
                area << QPointF(xOf(0) - 3, yOf(base[0]));
            }
            painter.setPen(QColor((color.red() + previous.red()) / 3, (color.green() + previous.green()) / 3, (color.blue() + previous.blue()) / 3));
            painter.setBrush(color);
            painter.drawPolygon(area);
            for (int n = 0; n < nCount; ++n)
            {
                base[n] += m_series[s].m_values[units[n]];
            }
            previous = color;
        }
    }
    else
    {
        painter.setRenderHint(QPainter::Antialiasing);
        for (qsizetype s = 0; s < m_series.size(); ++s)
        {
            const QColor color = SeriesColor(s);
            painter.setPen(color);
            painter.setBrush(color);
            for (int n = 0; n < nCount; ++n)
            {
                const qsizetype nUnit = units[n];
                const double dValue = m_series[s].m_values[nUnit];
                const QPointF point(xOf(n), yOf(dValue));
                // MyGraph leaves out a line between two zero values.
                if ( n > 0 && (dValue != 0 || m_series[s].m_values[units[n - 1]] != 0) )
                {
                    painter.drawLine(QPointF(xOf(n - 1), yOf(m_series[s].m_values[units[n - 1]])), point);
                }
                const QRectF marker(point.x() - 3, point.y() - 3, 6, 6);
                if ( dValue != 0 )
                {
                    painter.drawEllipse(marker);
                }
                if ( nCount < MAX_MARKER_UNITS )
                {
                    QPainterPath path;
                    path.addEllipse(marker);
                    m_regions.append({path, TipText(m_series[s].m_sName, dValue, UnitTotal(nUnit))});
                }
            }
        }
    }

    // The average line of MyGraph for bars and lines that are not stacked: the mean of the author means of the units.
    if ( bStacked )
    {
        return;
    }
    qint64 nSum = 0;
    for (const qsizetype nUnit : std::as_const(units))
    {
        nSum += std::llround(UnitTotal(nUnit)) / m_series.size();
    }
    const qint64 nAverage = nSum / nCount;
    const int nY = int(yOf(double(nAverage)));
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setPen(textColor);
    painter.drawLine(origin.x(), nY, origin.x() + nPlotWidth, nY);
    m_averageRect = QRect(origin.x(), nY - 2, nPlotWidth, 5);
    m_sAverageTip = tr("Average: %1 %2 (%3%)").arg(nAverage).arg(m_sYTitle).arg(nMax > 0 ? nAverage * 100 / nMax : 0);
}
