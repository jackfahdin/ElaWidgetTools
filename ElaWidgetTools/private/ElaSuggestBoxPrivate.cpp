#include "ElaSuggestBoxPrivate.h"

#include "ElaBaseListView.h"
#include "ElaColorAnimation.h"
#include "ElaLineEdit.h"
#include "ElaSuggestBoxSearchViewContainer.h"
#include "ElaSuggestModel.h"
#include "ElaTheme.h"

#include <QApplication>
#include <QRegion>
#include <QSignalBlocker>
#include <QTimer>
#include <QUuid>
#include <QVariantAnimation>

ElaSuggestBoxPrivate::ElaSuggestBoxPrivate(QObject* parent) : QObject{parent}
{
    _popupAnimation = new QVariantAnimation(this);
    connect(_popupAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        if (_popupAnimation->state() == QAbstractAnimation::Running)
        {
            _applyPopupReveal(value.toReal());
        }
    });
}
ElaSuggestBoxPrivate::~ElaSuggestBoxPrivate() = default;

void ElaSuggestBoxPrivate::onThemeModeChanged(ElaThemeType::ThemeMode themeMode)
{
    _themeMode = themeMode;
    _searchEdit->removeAction(_themeMode == ElaThemeType::Light ? _darkSearchAction : _lightSearchAction);
    _searchEdit->addAction(_themeMode == ElaThemeType::Light ? _lightSearchAction : _darkSearchAction,
                           QLineEdit::TrailingPosition);
    _searchEdit->update();
}

void ElaSuggestBoxPrivate::_publishPending()
{
    Q_Q(ElaSuggestBox);
    const bool pending = _activeRequestId != 0;
    if (_pendingNotified != pending)
    {
        _pendingNotified = pending;
        Q_EMIT q->searchPendingChanged(pending);
    }
}

bool ElaSuggestBoxPrivate::_cancelRequest()
{
    Q_Q(ElaSuggestBox);
    const auto keepAlive = q->d_ptr;
    const QPointer<ElaSuggestBox> alive(q);
    const quint64 revision = _queryRevision;
    _searchTimer->stop();
    const quint64 id = _activeRequestId;
    const bool dispatched = _requestDispatched;
    _activeRequestId = 0;
    _requestDispatched = false;
    if (id)
    {
        if (dispatched)
        {
            Q_EMIT q->searchCancelled(id);
            if (!alive || revision != _queryRevision)
            {
                return false;
            }
        }
    }
    _publishPending();
    return alive && revision == _queryRevision;
}

void ElaSuggestBoxPrivate::onSearchEditTextEdit(const QString& searchText)
{
    Q_Q(ElaSuggestBox);
    const QString query = searchText;
    ++_queryRevision;
    if (!_cancelRequest())
    {
        return;
    }
    if (query.isEmpty())
    {
        _showSuggestions({});
        return;
    }
    if (_asyncSearchEnabled)
    {
        _showSuggestions({});
        _activeRequestId = ++_nextRequestId;
        _searchTimer->start(_debounceInterval);
        _publishPending();
        return;
    }
    QList<ElaSuggestBox::SuggestData> matches;
    for (const auto& suggestion : _suggestions)
    {
        if (suggestion.getSuggestText().contains(query, _pCaseSensitivity))
        {
            matches.append(suggestion);
        }
    }
    _showSuggestions(matches);
}

void ElaSuggestBoxPrivate::_showSuggestions(const QList<ElaSuggestBox::SuggestData>& suggestions)
{
    Q_Q(ElaSuggestBox);
    _searchModel->setSearchSuggestion(suggestions);
    _searchView->setCurrentIndex({});
    if (suggestions.isEmpty())
    {
        _animatePopupTo(0.0);
        return;
    }
    if (!q->isVisible() || !_searchViewBaseWidget)
    {
        return;
    }

    QWidget* host = q->window();
    if (_searchViewBaseWidget->parentWidget() != host)
    {
        _popupAnimation->stop();
        _searchViewBaseWidget->setParent(host);
    }
    const QRect available = host->rect();
    const QRect editRect(_searchEdit->mapTo(host, QPoint()), _searchEdit->size());
    const QMargins shadowMargins = eTheme->getShadowMargins();
    const QMargins contentMargins = _searchViewBaseWidget->contentsMargins() - shadowMargins;
    const int verticalPadding = contentMargins.top() + contentMargins.bottom();
    const int shownRowCount = qMin<int>(4, suggestions.size());
    const int desiredHeight = shownRowCount * _searchView->sizeHintForRow(0) + verticalPadding;
    const int spaceBelow = available.bottom() - editRect.bottom();
    const int spaceAbove = editRect.top() - available.top();
    _isPopupAbove = spaceBelow < desiredHeight && spaceAbove > spaceBelow;
    const int bodyHeight = qMin(desiredHeight, _isPopupAbove ? spaceAbove : spaceBelow);
    const int bodyWidth = qMin(editRect.width(), available.width());
    if (bodyHeight <= verticalPadding || bodyWidth <= contentMargins.left() + contentMargins.right())
    {
        _popupAnimation->stop();
        _applyPopupReveal(0.0);
        return;
    }
    const int bodyX = qBound(available.left(), editRect.left(), available.right() - bodyWidth + 1);
    const int bodyY = _isPopupAbove ? editRect.top() - bodyHeight : editRect.bottom() + 1;
    const QRect bodyRect(bodyX, bodyY, bodyWidth, bodyHeight);
    _searchViewBaseWidget->setGeometry(bodyRect.marginsAdded(shadowMargins));
    const QRect editInPopup = editRect.translated(-_searchViewBaseWidget->pos());
    _searchViewBaseWidget->setMask(QRegion(_searchViewBaseWidget->rect()).subtracted(editInPopup));
    _searchView->resize(_searchViewBaseWidget->contentsRect().size());
    _applyPopupReveal(_searchViewBaseWidget->isVisible() ? _popupProgress : 0.5);
    _animatePopupTo(1.0);
    _searchViewBaseWidget->show();
    _searchViewBaseWidget->raise();
}

void ElaSuggestBoxPrivate::onSearchViewClicked(const QModelIndex& index)
{
    Q_Q(ElaSuggestBox);
    const auto* suggestion = index.isValid() ? _searchModel->getSearchSuggestion(index.row()) : nullptr;
    if (!suggestion)
    {
        return;
    }
    // 模型重置前复制数据；设置选中文字不应触发另一轮搜索。
    const auto data = *suggestion;
    {
        const QSignalBlocker blocker(_searchEdit);
        _searchEdit->setText(data.getSuggestText());
    }
    const QPointer<ElaSuggestBox> alive(q);
    q->cancelSearch();
    if (alive)
    {
        Q_EMIT q->suggestionClicked(data);
    }
}

void ElaSuggestBoxPrivate::_animatePopupTo(qreal progress)
{
    Q_Q(ElaSuggestBox);
    if (!ElaColorAnimation::getIsAnimationEnabled(q) || !QApplication::isEffectEnabled(Qt::UI_AnimateCombo))
    {
        _popupAnimation->stop();
        _applyPopupReveal(progress);
        return;
    }
    if (_popupAnimation->state() == QAbstractAnimation::Running && _popupAnimation->endValue().toReal() == progress)
    {
        return;
    }
    _popupAnimation->stop();
    if (_popupProgress == progress)
    {
        return;
    }
    if (progress > _popupProgress)
    {
        QEasingCurve easing(QEasingCurve::BezierSpline);
        easing.addCubicBezierSegment(QPointF(0, 0), QPointF(0, 1), QPointF(1, 1));
        _popupAnimation->setEasingCurve(easing);
        _popupAnimation->setDuration(180);
    }
    else
    {
        _popupAnimation->setEasingCurve(QEasingCurve::OutCubic);
        _popupAnimation->setDuration(150);
    }
    _popupAnimation->setStartValue(_popupProgress);
    _popupAnimation->setEndValue(progress);
    _popupAnimation->start();
}

void ElaSuggestBoxPrivate::_applyPopupReveal(qreal progress)
{
    _popupProgress = progress;
    if (!_searchViewBaseWidget)
    {
        return;
    }
    if (progress <= 0.0)
    {
        _searchViewBaseWidget->hide();
        _searchModel->setSearchSuggestion({});
        return;
    }

    QRect bodyRect = _searchViewBaseWidget->rect().marginsRemoved(eTheme->getShadowMargins());
    const int visibleHeight = qMax(1, qRound(bodyRect.height() * progress));
    if (_isPopupAbove)
    {
        bodyRect.setTop(bodyRect.bottom() - visibleHeight + 1);
    }
    else
    {
        bodyRect.setHeight(visibleHeight);
    }
    _searchViewBaseWidget->setBodyRect(bodyRect);
    const QRect contentRect = _searchViewBaseWidget->contentsRect();
    const int offset = qRound(24.0 * (1.0 - progress)) * (_isPopupAbove ? 1 : -1);
    _searchView->move(contentRect.topLeft() + QPoint(0, offset));
    const QRect clipRect =
        bodyRect.intersected(contentRect).translated(-_searchView->pos()).intersected(_searchView->rect());
    _searchView->setMask(clipRect == _searchView->rect() ? QRegion() : QRegion(clipRect));
    _searchView->setVisible(!clipRect.isEmpty());
}
