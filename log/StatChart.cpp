#include "StatChart.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include <QPainter>

static constexpr int MARGIN = 8;
static constexpr int LEGEND_BOX = 12;

CStatChart::CStatChart(QWidget &parent)
    : QWidget(&parent)
{
    setMinimumSize(400, 250);
}

void CStatChart::SetChart(const QString &sTitle, const QString &sXTitle, const QString &sYTitle, const QStringList &groups,
                          const QList<CChartSeries> &series, EChartStyle nStyle)
{
    m_sTitle = sTitle;
    m_sXTitle = sXTitle;
    m_sYTitle = sYTitle;
    m_groups = groups;
    m_series = series;
    m_nStyle = nStyle;
    update();
}

// The step of the y axis for about five lines: 1, 2 or 5 times a power of 10, and at least 1 for counts.
static double AxisStep(double dMax)
{
    const double dRaw = std::max(dMax / 5, 1.0);
    const double dPower = std::pow(10.0, std::floor(std::log10(dRaw)));
    const double dFactor = dRaw / dPower;
    return (dFactor <= 1 ? 1 : dFactor <= 2 ? 2 : dFactor <= 5 ? 5 : 10) * dPower;
}

void CStatChart::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), palette().color(QPalette::Base));
    painter.setPen(palette().color(QPalette::Text));

    QFont titleFont = font();
    titleFont.setPointSizeF(titleFont.pointSizeF() * 1.6);
    painter.setFont(titleFont);
    const int nTitleHeight = QFontMetrics(titleFont).height();
    painter.drawText(QRect(0, MARGIN, width(), nTitleHeight), Qt::AlignHCenter, m_sTitle);
    painter.setFont(font());
    const QFontMetrics metrics(font());
    const int nLine = metrics.height();
    const int nTop = 2 * MARGIN + nTitleHeight;

    // The legend at the right side, as in TortoiseGit: the name and the colour of each series.
    int nLegendWidth = 0;
    for (const CChartSeries &series : m_series)
    {
        nLegendWidth = std::max(nLegendWidth, metrics.horizontalAdvance(series.m_sName));
    }
    nLegendWidth = std::min(nLegendWidth + LEGEND_BOX + 3 * MARGIN, width() / 3);
    const QRect legend(width() - nLegendWidth, nTop, nLegendWidth - MARGIN, height() - nTop - MARGIN);
    painter.drawRect(legend);
    int nY = legend.top() + MARGIN / 2;
    for (const CChartSeries &series : m_series)
    {
        const QRect textRect(legend.left() + MARGIN / 2, nY, legend.width() - LEGEND_BOX - 2 * MARGIN, nLine);
        // The authors that the height of the legend cannot show.
        if ( nY + 2 * nLine > legend.bottom() )
        {
            painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("..."));
            break;
        }
        painter.fillRect(QRect(legend.right() - MARGIN / 2 - LEGEND_BOX, nY + (nLine - LEGEND_BOX) / 2, LEGEND_BOX, LEGEND_BOX), series.m_color);
        painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, metrics.elidedText(series.m_sName, Qt::ElideRight, textRect.width()));
        nY += nLine;
    }

    const QRect area(MARGIN, nTop, legend.left() - 2 * MARGIN, height() - nTop - MARGIN);
    if ( m_nStyle == EChartStyle::Pie )
    {
        PaintPie(painter, area);
        return;
    }
    PaintAxesAndData(painter, area);
}

void CStatChart::PaintPie(QPainter &painter, const QRect &area) const
{
    QList<double> totals;
    double dSum = 0;
    for (const CChartSeries &series : m_series)
    {
        totals << std::accumulate(series.m_values.cbegin(), series.m_values.cend(), 0.0);
        dSum += totals.last();
    }
    // An empty log, or a graph of changed lines for revisions without changed lines.
    if ( dSum <= 0 )
    {
        return;
    }
    const int nSize = std::min(area.width(), area.height()) - 2 * MARGIN;
    const QRect circle(area.center().x() - nSize / 2, area.center().y() - nSize / 2, nSize, nSize);
    painter.setPen(palette().color(QPalette::Base));
    double dStart = 90 * 16;
    for (qsizetype i = 0; i < m_series.size(); ++i)
    {
        const double dSpan = -totals[i] / dSum * 360 * 16;
        painter.setBrush(m_series[i].m_color);
        painter.drawPie(circle, int(std::lround(dStart)), int(std::lround(dSpan)));
        dStart += dSpan;
    }
}

void CStatChart::PaintAxesAndData(QPainter &painter, const QRect &area) const
{
    const bool bStacked = m_nStyle == EChartStyle::LineStacked || m_nStyle == EChartStyle::BarStacked;
    const qsizetype nGroups = m_groups.size();
    // The largest value, or for a stacked style the largest sum of a group.
    double dMax = 0;
    for (qsizetype g = 0; g < nGroups; ++g)
    {
        double dSum = 0;
        for (const CChartSeries &series : m_series)
        {
            dSum += series.m_values[g];
            dMax = std::max(dMax, series.m_values[g]);
        }
        dMax = bStacked ? std::max(dMax, dSum) : dMax;
    }
    const double dStep = AxisStep(dMax);
    const double dAxisMax = std::max(1.0, std::ceil(dMax / dStep)) * dStep;

    const QFontMetrics metrics(painter.font());
    const int nLine = metrics.height();
    // The steps are whole numbers: no exponent for large numbers of lines.
    auto label = [](double dValue) { return QString::number(qint64(std::llround(dValue))); };
    const int nLabelWidth = metrics.horizontalAdvance(label(dAxisMax));
    const QRect plot(QPoint(area.left() + nLine + 2 * MARGIN + nLabelWidth, area.top() + nLine / 2),
                     QPoint(area.right(), area.bottom() - 2 * nLine - MARGIN));
    // A window too small for a graph.
    if ( plot.width() <= 0 || plot.height() <= 0 )
    {
        return;
    }
    auto yOf = [&](double dValue) { return plot.bottom() - dValue / dAxisMax * plot.height(); };

    const QColor textColor = palette().color(QPalette::Text);
    const QColor gridColor = palette().color(QPalette::Midlight);
    for (double dValue = 0; dValue <= dAxisMax + dStep / 2; dValue += dStep)
    {
        const double dY = yOf(dValue);
        painter.setPen(gridColor);
        painter.drawLine(QPointF(plot.left(), dY), QPointF(plot.right(), dY));
        painter.setPen(textColor);
        painter.drawText(QRectF(plot.left() - MARGIN - nLabelWidth, dY - nLine / 2.0, nLabelWidth, nLine), Qt::AlignRight | Qt::AlignVCenter, label(dValue));
    }
    painter.drawLine(plot.bottomLeft(), plot.topLeft());
    painter.drawLine(plot.bottomLeft(), plot.bottomRight());
    painter.save();
    painter.translate(area.left() + nLine, plot.center().y());
    painter.rotate(-90);
    painter.drawText(QRect(-plot.height() / 2, -nLine, plot.height(), nLine), Qt::AlignCenter, metrics.elidedText(m_sYTitle, Qt::ElideRight, plot.height()));
    painter.restore();
    painter.drawText(QRect(plot.left(), plot.bottom() + nLine + MARGIN, plot.width(), nLine), Qt::AlignHCenter, m_sXTitle);

    // An empty log has no groups.
    if ( nGroups == 0 )
    {
        return;
    }
    const double dGroup = double(plot.width()) / nGroups;
    // Each n-th label of the x axis, so that the labels do not overlap.
    int nWidest = 0;
    for (const QString &sGroup : m_groups)
    {
        nWidest = std::max(nWidest, metrics.horizontalAdvance(sGroup));
    }
    const qsizetype nEvery = std::max<qsizetype>(1, qsizetype(std::ceil((nWidest + MARGIN) / dGroup)));
    for (qsizetype g = 0; g < nGroups; g += nEvery)
    {
        const double dX = plot.left() + (g + 0.5) * dGroup;
        painter.drawText(QRectF(dX - nWidest, plot.bottom() + 2, 2.0 * nWidest, nLine), Qt::AlignHCenter | Qt::AlignTop, m_groups[g]);
    }

    // For a stacked style: the sum of the series below in each group.
    QList<double> base(nGroups, 0.0);
    const double dBarWidth = m_nStyle == EChartStyle::Bar ? dGroup * 0.8 / std::max<qsizetype>(1, m_series.size()) : dGroup * 0.6;
    for (qsizetype k = 0; k < m_series.size(); ++k)
    {
        const CChartSeries &series = m_series[k];
        if ( m_nStyle == EChartStyle::Line || m_nStyle == EChartStyle::LineStacked )
        {
            QPolygonF points;
            for (qsizetype g = 0; g < nGroups; ++g)
            {
                points << QPointF(plot.left() + (g + 0.5) * dGroup, yOf(series.m_values[g] + base[g]));
            }
            painter.setPen(QPen(series.m_color, 1.5));
            painter.setBrush(series.m_color);
            painter.drawPolyline(points);
            for (const QPointF &point : points)
            {
                painter.drawEllipse(point, 2.5, 2.5);
            }
        }
        else
        {
            painter.setPen(Qt::NoPen);
            painter.setBrush(series.m_color);
            for (qsizetype g = 0; g < nGroups; ++g)
            {
                const double dLeft = m_nStyle == EChartStyle::Bar ? plot.left() + g * dGroup + dGroup * 0.1 + k * dBarWidth : plot.left() + g * dGroup + dGroup * 0.2;
                const double dTop = yOf(series.m_values[g] + base[g]);
                painter.drawRect(QRectF(dLeft, dTop, dBarWidth, yOf(base[g]) - dTop));
            }
        }
        if ( bStacked )
        {
            for (qsizetype g = 0; g < nGroups; ++g)
            {
                base[g] += series.m_values[g];
            }
        }
    }
}
