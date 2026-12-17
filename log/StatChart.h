#ifndef __STAT_CHART_H__
#define __STAT_CHART_H__
#pragma once

#include <QList>
#include <QPainterPath>
#include <QRect>
#include <QStringList>
#include <QWidget>

// The graph styles of the statistics window of TortoiseGit, in the order of its buttons.
enum class EChartStyle
{
    Pie,
    LineStacked,
    Line,
    BarStacked,
    Bar
};

// One author of the chart (a "group" of MyGraph of TortoiseGit): a value for each unit of the x axis.
class CChartSeries final
{
// Attributes
public:
    QString m_sName;
    QList<double> m_values;
};

// A chart with a title, axes and a legend, with the drawing rules, sizes and colours of MyGraph, the graph of the
// statistics window of TortoiseGit.
class CStatChart final : public QWidget
{
// Construction
public:
    explicit CStatChart(QWidget &parent);

// Operations
public:
    // units: the labels of the x axis. sYTitle also names the values in the tooltips.
    void SetChart(const QString &sTitle, const QString &sXTitle, const QString &sYTitle, const QStringList &units,
                  const QList<CChartSeries> &series, EChartStyle nStyle);

// Implementation
protected:
    bool event(QEvent *pEvent) override;
    void paintEvent(QPaintEvent *pEvent) override;

private:
    QColor SeriesColor(qsizetype nSeries) const;
    // The sum of the values of all authors in unit nUnit.
    double UnitTotal(qsizetype nUnit) const;
    // Draws the legend and gives its width; 0 without a legend.
    int PaintLegend(QPainter &painter);
    void PaintPies(QPainter &painter, int nTitleBottom, int nLegendWidth);
    void PaintAxesAndData(QPainter &painter, int nTitleBottom, int nLegendWidth);
    QString TipText(const QString &sName, double dValue, double dTotal) const;

// Attributes
private:
    QString m_sTitle;
    QString m_sXTitle;
    QString m_sYTitle;
    QStringList m_units;
    QList<CChartSeries> m_series;
    EChartStyle m_nStyle {EChartStyle::Line};

    // The parts of the last picture for the tooltips.
    QRect m_titleRect;
    QRect m_legendRect;
    QList<std::pair<QPainterPath, QString>> m_regions;
    QRect m_averageRect;  // the average line with 2 pixels above and below; empty without it
    QString m_sAverageTip;
};

#endif
