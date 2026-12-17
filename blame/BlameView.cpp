#include "BlameView.h"

#include <algorithm>

#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDateTime>
#include <QFontDatabase>
#include <QPainter>
#include <QScrollBar>
#include <QTextBlock>

// The sizes of TortoiseGitBlame: the locator bar, the space after it, and the space after the text of each column.
static constexpr int LOCATOR_WIDTH = 10;
static constexpr int BLAME_SPACE = 5;
static constexpr int COLUMN_SPACE = 5;

// The colour that is nPercent of the way from a to b.
static QColor Blend(const QColor &a, const QColor &b, int nPercent)
{
    return QColor((a.red() * (100 - nPercent) + b.red() * nPercent) / 100,
                  (a.green() * (100 - nPercent) + b.green() * nPercent) / 100,
                  (a.blue() * (100 - nPercent) + b.blue() * nPercent) / 100);
}

static QString DateText(qint64 nTime)
{
    return QDateTime::fromSecsSinceEpoch(nTime).toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

// The blame area at the left of the text. It sends its paint and mouse events to the view.
class CBlameMargin final : public QWidget
{
// Construction
public:
    explicit CBlameMargin(CBlameView &view)
        : QWidget(&view)
        , m_view(view)
    {
        setMouseTracking(true);
    }

// Implementation
protected:
    void paintEvent(QPaintEvent *pEvent) override
    {
        m_view.PaintMargin(*pEvent);
    }

    void mousePressEvent(QMouseEvent *pEvent) override
    {
        const int nLine = m_view.LineAt(int(pEvent->position().y()));
        if ( pEvent->button() == Qt::LeftButton && nLine >= 0 )
        {
            emit m_view.lineClicked(nLine, pEvent->modifiers() == Qt::ControlModifier);
        }
    }

    void mouseMoveEvent(QMouseEvent *pEvent) override
    {
        const int nLine = m_view.LineAt(int(pEvent->position().y()));
        if ( nLine == m_view.m_nHoverLine )
        {
            return;
        }
        m_view.SetHoverLine(nLine);
        if ( nLine >= 0 )
        {
            emit m_view.lineHovered(nLine, pEvent->globalPosition().toPoint());
        }
    }

    void leaveEvent(QEvent *) override
    {
        m_view.SetHoverLine(-1);
    }

    void contextMenuEvent(QContextMenuEvent *pEvent) override
    {
        const int nLine = m_view.LineAt(pEvent->pos().y());
        if ( nLine >= 0 )
        {
            emit m_view.lineMenu(nLine, pEvent->globalPos());
        }
    }

    // The wheel over the blame area scrolls the text, as in TortoiseGitBlame.
    void wheelEvent(QWheelEvent *pEvent) override
    {
        QCoreApplication::sendEvent(m_view.viewport(), pEvent);
    }

// Attributes
private:
    CBlameView &m_view;
};

CBlameView::CBlameView(QWidget &parent)
    : QPlainTextEdit(&parent)
{
    setReadOnly(true);
    setUndoRedoEnabled(false);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    // Without a fixed-pitch system font (a minimal system), the font family "monospace".
    if ( !QFontInfo(font).fixedPitch() )
    {
        font.setFamily(QStringLiteral("monospace"));
    }
    setFont(font);
    // TortoiseGitBlame shows tabs with the tab size 4.
    setTabStopDistance(4 * fontMetrics().horizontalAdvance(QLatin1Char(' ')));
    m_pMargin = new CBlameMargin(*this);
    UpdateColors();
    connect(this, &QPlainTextEdit::updateRequest, this, [this](const QRect &rect, int nDy)
    {
        if ( nDy != 0 )
        {
            m_pMargin->scroll(0, nDy);
            // The locator bar shows the visible lines: it changes with each scroll.
            m_pMargin->update(0, 0, LOCATOR_WIDTH, m_pMargin->height());
            return;
        }
        m_pMargin->update(0, rect.y(), m_pMargin->width(), rect.height());
    });
}

void CBlameView::SetBlame(const QStringList &lines, const CBlameData &data, int nLogCount)
{
    m_data = data;
    m_nLogCount = nLogCount;
    m_selected.clear();
    m_nHoverLine = -1;
    m_nFoundLine = -1;
    setPlainText(lines.join(QLatin1Char('\n')));
    UpdateMarginWidth();
}

const CBlameData &CBlameView::Data() const
{
    return m_data;
}

void CBlameView::SetColumns(const CBlameColumns &columns)
{
    m_columns = columns;
    UpdateMarginWidth();
}

void CBlameView::SetColorByAge(bool bColorByAge)
{
    m_bColorByAge = bColorByAge;
    viewport()->update();
    m_pMargin->update();
}

void CBlameView::SetSelected(const QSet<int> &commits)
{
    m_selected = commits;
    viewport()->update();
    m_pMargin->update();
}

const QSet<int> &CBlameView::Selected() const
{
    return m_selected;
}

void CBlameView::SetFoundLine(int nLine)
{
    m_nFoundLine = nLine;
    m_pMargin->update();
}

int CBlameView::FirstVisibleLine() const
{
    return firstVisibleBlock().blockNumber();
}

void CBlameView::ScrollToLine(int nLine)
{
    // The scroll bar of QPlainTextEdit counts the layout lines: a wrapped line has more than one.
    verticalScrollBar()->setValue(document()->findBlockByNumber(nLine).firstLineNumber());
}

void CBlameView::GoToLine(int nLine, bool bSelect)
{
    QTextCursor cursor(document()->findBlockByNumber(nLine));
    // The selection goes from the end of the line to the caret at its start: the text does not scroll to the right.
    if ( bSelect )
    {
        cursor.movePosition(QTextCursor::EndOfBlock);
        cursor.movePosition(QTextCursor::StartOfBlock, QTextCursor::KeepAnchor);
    }
    // A line that is not visible goes a third from the top before the caret moves: setTextCursor would show it at the border.
    const int nFirst = FirstVisibleLine();
    const int nLast = LineAt(viewport()->height() - 1);
    if ( nLine < nFirst || (nLast >= 0 && nLine > nLast) )
    {
        const int nVisible = std::max(1, viewport()->height() / fontMetrics().lineSpacing());
        ScrollToLine(std::max(0, nLine - nVisible / 3));
    }
    setTextCursor(cursor);
}

void CBlameView::resizeEvent(QResizeEvent *pEvent)
{
    QPlainTextEdit::resizeEvent(pEvent);
    const QRect contents = contentsRect();
    m_pMargin->setGeometry(contents.left(), contents.top(), viewportMargins().left(), contents.height());
}

// The age colour and the colour of the selected commits fill the background of the text lines, as in TortoiseGitBlame.
void CBlameView::paintEvent(QPaintEvent *pEvent)
{
    {
        QPainter painter(viewport());
        const QPointF offset = contentOffset();
        for (QTextBlock block = firstVisibleBlock(); block.isValid(); block = block.next())
        {
            const QRectF rect = blockBoundingGeometry(block).translated(offset);
            // An empty text has one empty block without a line: an empty file, and the time before git gives the blame.
            if ( rect.top() > pEvent->rect().bottom() || block.blockNumber() >= m_data.m_lines.size() )
            {
                break;
            }
            const QColor color = LineColor(block.blockNumber());
            if ( color.isValid() )
            {
                painter.fillRect(QRectF(0, rect.top(), viewport()->width(), rect.height()), color);
            }
        }
    }
    QPlainTextEdit::paintEvent(pEvent);
}

void CBlameView::changeEvent(QEvent *pEvent)
{
    QPlainTextEdit::changeEvent(pEvent);
    if ( pEvent->type() == QEvent::PaletteChange )
    {
        UpdateColors();
    }
}

void CBlameView::UpdateColors()
{
    const QPalette &colors = palette();
    const bool bDark = colors.color(QPalette::Base).lightness() < 128;
    m_newColor = bDark ? QColor(80, 80, 0) : QColor(255, 255, 80);
    m_oldColor = bDark ? QColor(0x20, 0x20, 0x20) : QColor(255, 255, 255);
    m_selectedColor = bDark ? Blend(QColor(0, 30, 80), QColor(0xDD, 0xDD, 0xDD), 15)
                            : Blend(colors.color(QPalette::Highlight), colors.color(QPalette::HighlightedText), 35);
    m_selectedText = bDark ? QColor(0xDD, 0xDD, 0xDD) : colors.color(QPalette::HighlightedText);
    m_hoverColor = Blend(colors.color(QPalette::Base), colors.color(QPalette::Text), 20);
    m_numberText = bDark ? QColor(140, 140, 140) : QColor(109, 109, 109);
    m_numberBack = bDark ? QColor(0x20, 0x20, 0x20) : QColor(230, 230, 230);
}

// Each column is as wide as its widest text and a space, as in TortoiseGitBlame.
void CBlameView::UpdateMarginWidth()
{
    const QFontMetrics metrics = fontMetrics();
    auto widest = [&metrics](const auto &texts)
    {
        int nWidth = 0;
        for (const QString &sText : texts)
        {
            nWidth = std::max(nWidth, metrics.horizontalAdvance(sText));
        }
        return nWidth + COLUMN_SPACE;
    };
    QSet<QString> authors;
    QSet<QString> dates;
    for (const CBlameCommit &commit : std::as_const(m_data.m_commits))
    {
        authors << commit.m_sAuthor;
        dates << DateText(commit.m_nAuthorTime);
    }
    QSet<QString> paths;
    int nMaxOrigLine = 0;
    for (const CBlameLine &line : std::as_const(m_data.m_lines))
    {
        paths << line.m_sPath;
        nMaxOrigLine = std::max(nMaxOrigLine, line.m_nOrigLine);
    }
    m_nHashWidth = m_columns.m_bLogId ? widest(QStringList{QString(QString::number(m_nLogCount).size(), QLatin1Char('8'))})
                                      : widest(QStringList{QStringLiteral("ffffffff")});
    m_nAuthorWidth = m_columns.m_bAuthor ? widest(authors) : 0;
    m_nDateWidth = m_columns.m_bDate ? widest(dates) : 0;
    m_nPathWidth = m_columns.m_bPath ? widest(paths) : 0;
    // TortoiseGitBlame writes the original line number with at least 5 digits.
    m_nOrigLineWidth = m_columns.m_bOrigLine ? widest(QStringList{QString(std::max<qsizetype>(5, QString::number(nMaxOrigLine).size()), QLatin1Char('8'))}) : 0;
    m_nNumberWidth = int(QString::number(m_data.m_lines.size()).size() + 2) * metrics.horizontalAdvance(QLatin1Char('8'));
    setViewportMargins(LOCATOR_WIDTH + BLAME_SPACE + m_nHashWidth + m_nAuthorWidth + m_nDateWidth + m_nPathWidth + m_nOrigLineWidth + m_nNumberWidth, 0, 0, 0);
    const QRect contents = contentsRect();
    m_pMargin->setGeometry(contents.left(), contents.top(), viewportMargins().left(), contents.height());
    m_pMargin->update();
}

QColor CBlameView::LineColor(int nLine) const
{
    const int nCommit = m_data.m_lines[nLine].m_nCommit;
    if ( m_selected.contains(nCommit) )
    {
        return m_selectedColor;
    }
    const int nIndex = m_data.m_commits[nCommit].m_nLogIndex;
    if ( !m_bColorByAge || nIndex < 0 )
    {
        return QColor();
    }
    // The newest revision of the log is almost the new colour, the oldest almost the old colour.
    return Blend(m_oldColor, m_newColor, std::clamp((m_nLogCount - nIndex) * 100 / (m_nLogCount + 1), 0, 100));
}

int CBlameView::LineAt(int nY) const
{
    const QPointF offset = contentOffset();
    for (QTextBlock block = firstVisibleBlock(); block.isValid(); block = block.next())
    {
        const QRectF rect = blockBoundingGeometry(block).translated(offset);
        if ( rect.top() > nY )
        {
            break;
        }
        // The empty block of an empty text is not a line.
        if ( nY < rect.bottom() )
        {
            return block.blockNumber() < m_data.m_lines.size() ? block.blockNumber() : -1;
        }
    }
    return -1;
}

void CBlameView::SetHoverLine(int nLine)
{
    m_nHoverLine = nLine;
    m_pMargin->update();
}

void CBlameView::PaintMargin(QPaintEvent &event)
{
    QPainter painter(m_pMargin);
    const QPalette &colors = palette();
    const int nHeight = m_pMargin->height();
    painter.fillRect(event.rect(), colors.color(QPalette::Base));
    const int nLines = int(m_data.m_lines.size());
    // An empty file has no lines.
    if ( nLines == 0 )
    {
        return;
    }

    // The locator bar: the colour of each line of the file, the visible lines a little darker, and lines at the start and
    // the end of the visible part.
    const int nFirst = FirstVisibleLine();
    int nLast = LineAt(viewport()->height() - 1);
    nLast = nLast < 0 ? nLines - 1 : nLast;
    const QColor textColor = colors.color(QPalette::Text);
    for (int i = 0; i < nLines; ++i)
    {
        const QColor color = LineColor(i);
        const QColor lineColor = color.isValid() ? color : colors.color(QPalette::Base);
        const int nTop = int(qint64(i) * nHeight / nLines);
        const int nBottom = int(qint64(i + 1) * nHeight / nLines);
        painter.fillRect(QRect(0, nTop, LOCATOR_WIDTH, std::max(1, nBottom - nTop)), nFirst <= i && i <= nLast ? Blend(lineColor, textColor, 10) : lineColor);
    }
    painter.setPen(textColor);
    painter.drawLine(0, int(qint64(nFirst) * nHeight / nLines), LOCATOR_WIDTH - 1, int(qint64(nFirst) * nHeight / nLines));
    const int nLastY = std::min(nHeight - 1, int(qint64(nLast + 1) * nHeight / nLines));
    painter.drawLine(0, nLastY, LOCATOR_WIDTH - 1, nLastY);

    const int nColumnsLeft = LOCATOR_WIDTH + BLAME_SPACE;
    const int nColumnsWidth = m_nHashWidth + m_nAuthorWidth + m_nDateWidth + m_nPathWidth + m_nOrigLineWidth;
    const int nNumberLeft = nColumnsLeft + nColumnsWidth;
    painter.fillRect(QRect(nNumberLeft, 0, m_nNumberWidth, nHeight), m_numberBack);
    const int nRowHeight = fontMetrics().lineSpacing();
    const QPointF offset = contentOffset();
    for (QTextBlock block = firstVisibleBlock(); block.isValid(); block = block.next())
    {
        const QRectF rect = blockBoundingGeometry(block).translated(offset);
        if ( rect.top() > event.rect().bottom() )
        {
            break;
        }
        const int nTop = int(rect.top());
        const int nLine = block.blockNumber();
        const CBlameLine &line = m_data.m_lines[nLine];
        const CBlameCommit &commit = m_data.m_commits[line.m_nCommit];
        const bool bSelected = m_selected.contains(line.m_nCommit);
        const QRect columns(nColumnsLeft, nTop, nColumnsWidth, int(rect.height()));
        if ( bSelected )
        {
            painter.fillRect(columns, m_selectedColor);
        }
        else if ( nLine == m_nHoverLine )
        {
            painter.fillRect(columns, m_hoverColor);
        }
        painter.setPen(bSelected ? m_selectedText : textColor);
        // The hash, the author and the date only on the first line of the lines of a commit, and on the first visible line.
        const bool bFirstOfCommit = nLine == nFirst || m_data.m_lines[nLine - 1].m_nCommit != line.m_nCommit;
        int nX = nColumnsLeft;
        auto column = [&](int nWidth, bool bShow, const QString &sText, Qt::Alignment align = Qt::AlignLeft)
        {
            if ( nWidth > 0 && bShow )
            {
                painter.drawText(QRect(nX, nTop, nWidth - COLUMN_SPACE, nRowHeight), int(align | Qt::AlignVCenter), sText);
            }
            nX += nWidth;
        };
        // The log ID of TortoiseGitBlame: 1 for the oldest revision of the log, 0 for a commit that the log does not show.
        column(m_nHashWidth, bFirstOfCommit, m_columns.m_bLogId ? QString::number(commit.m_nLogIndex < 0 ? 0 : m_nLogCount - commit.m_nLogIndex)
                                                                 : commit.m_sHash.left(8));
        column(m_nAuthorWidth, bFirstOfCommit, commit.m_sAuthor);
        column(m_nDateWidth, bFirstOfCommit, DateText(commit.m_nAuthorTime));
        // The path when it changes.
        column(m_nPathWidth, nLine == nFirst || m_data.m_lines[nLine - 1].m_sPath != line.m_sPath, line.m_sPath);
        column(m_nOrigLineWidth, true, QString::number(line.m_nOrigLine), Qt::AlignRight);
        if ( nLine == m_nFoundLine )
        {
            painter.setPen(QPen(textColor, 2));
            painter.drawRect(columns.adjusted(1, 1, -1, -1));
        }
        painter.setPen(m_numberText);
        painter.drawText(QRect(nNumberLeft, nTop, m_nNumberWidth - fontMetrics().horizontalAdvance(QLatin1Char('8')), nRowHeight), int(Qt::AlignRight | Qt::AlignVCenter), QString::number(nLine + 1));
    }
}
