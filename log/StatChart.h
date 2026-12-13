#ifndef __STAT_CHART_H__
#define __STAT_CHART_H__
#pragma once

#include <QColor>
#include <QList>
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

// One line, one bar colour or one pie slice of the chart: a value for each group of the x axis.
class CChartSeries final
{
// Attributes
public:
    QString m_sName;
    QColor m_color;
    QList<double> m_values;
};

// A chart with a title, axes and a legend, as the graphs of the statistics window of TortoiseGit.
class CStatChart final : public QWidget
{
// Construction
public:
    explicit CStatChart(QWidget &parent);

// Operations
public:
    // groups: the labels of the x axis. A pie shows the sum of each series.
    void SetChart(const QString &sTitle, const QString &sXTitle, const QString &sYTitle, const QStringList &groups,
                  const QList<CChartSeries> &series, EChartStyle nStyle);

// Implementation
protected:
    void paintEvent(QPaintEvent *pEvent) override;

private:
    void PaintPie(QPainter &painter, const QRect &area) const;
    void PaintAxesAndData(QPainter &painter, const QRect &area) const;

// Attributes
private:
    QString m_sTitle;
    QString m_sXTitle;
    QString m_sYTitle;
    QStringList m_groups;
    QList<CChartSeries> m_series;
    EChartStyle m_nStyle {EChartStyle::Line};
};

#endif
