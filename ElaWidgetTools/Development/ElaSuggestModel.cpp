#include "ElaSuggestModel.h"

#include <algorithm>

ElaSuggestModel::ElaSuggestModel(QObject* parent) : QAbstractListModel{parent}
{
}
ElaSuggestModel::~ElaSuggestModel() = default;

int ElaSuggestModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : _suggestions.count();
}

QVariant ElaSuggestModel::data(const QModelIndex& index, int role) const
{
    const auto* suggestion = index.isValid() ? getSearchSuggestion(index.row()) : nullptr;
    if (!suggestion)
    {
        return {};
    }
    if (role == Qt::DisplayRole)
    {
        return suggestion->getSuggestText();
    }
    if (role == Qt::UserRole)
    {
        return QVariant::fromValue(*suggestion);
    }
    return {};
}

void ElaSuggestModel::setSearchSuggestion(const QList<ElaSuggestBox::SuggestData>& suggestions)
{
    const auto equal = [](const ElaSuggestBox::SuggestData& left, const ElaSuggestBox::SuggestData& right) {
        return left.getElaIcon() == right.getElaIcon() && left.getSuggestText() == right.getSuggestText() &&
               left.getSuggestKey() == right.getSuggestKey() && left.getSuggestData() == right.getSuggestData();
    };
    if (_suggestions.size() == suggestions.size() &&
        std::equal(_suggestions.cbegin(), _suggestions.cend(), suggestions.cbegin(), equal))
    {
        return;
    }
    beginResetModel();
    _suggestions = suggestions;
    endResetModel();
}

const ElaSuggestBox::SuggestData* ElaSuggestModel::getSearchSuggestion(int row) const
{
    return row < 0 || row >= _suggestions.count() ? nullptr : &_suggestions[row];
}
