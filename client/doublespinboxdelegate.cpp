#include "doublespinboxdelegate.h"

doublespinboxdelegate::doublespinboxdelegate() {}

#ifndef DOUBLESPINBOXDELEGATE_H
#define DOUBLESPINBOXDELEGATE_H

#include <QStyledItemDelegate>
#include <QDoubleSpinBox>

class DoubleSpinBoxDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit DoubleSpinBoxDelegate(QObject *parent = nullptr)
        : QStyledItemDelegate(parent) {}

    QWidget *createEditor(QWidget *parent,
                          const QStyleOptionViewItem &,
                          const QModelIndex &) const override
    {
        QDoubleSpinBox *editor = new QDoubleSpinBox(parent);
        editor->setDecimals(3);
        editor->setRange(0.0, 10000.0);
        return editor;
    }

    void setEditorData(QWidget *editor,
                       const QModelIndex &index) const override
    {
        double value = index.data(Qt::EditRole).toDouble();
        static_cast<QDoubleSpinBox*>(editor)->setValue(value);
    }

    void setModelData(QWidget *editor,
                      QAbstractItemModel *model,
                      const QModelIndex &index) const override
    {
        double value = static_cast<QDoubleSpinBox*>(editor)->value();
        model->setData(index, value);
    }
};

#endif
