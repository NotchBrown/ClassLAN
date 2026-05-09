#include "widget/path_editor/class_path_editor.h"

#include "service/student_mgmt_service.h"
#include "ui_class_path_editor.h"
#include <QMdiSubWindow>

ClassPathEditorWidget::ClassPathEditorWidget(StudentMgmtService *studentService, QWidget *parent)
    : QWidget(parent), ui(std::make_unique<Ui::PathEditorForm>()), m_service(studentService) {
  ui->setupUi(this);

  m_model = new QStandardItemModel(this);
  m_model->setHorizontalHeaderLabels({"SQLite Path", "Active"});
  ui->tableDBPath->setModel(m_model);
  ui->tableDBPath->horizontalHeader()->setStretchLastSection(true);
  ui->tableDBPath->verticalHeader()->setVisible(false);

  connect(ui->btnAddPath, &QPushButton::clicked, this, &ClassPathEditorWidget::onAddPathClicked);
  connect(ui->btnDelPath, &QPushButton::clicked, this, &ClassPathEditorWidget::onDeletePathClicked);
  connect(ui->btnExportTemplate, &QPushButton::clicked, this, &ClassPathEditorWidget::onNewDbClicked);
  connect(ui->btnApply, &QPushButton::clicked, this, &ClassPathEditorWidget::onApplyClicked);
  connect(ui->btnOK, &QPushButton::clicked, this, &ClassPathEditorWidget::onOkClicked);
  connect(ui->btnExit, &QPushButton::clicked, this, &ClassPathEditorWidget::onExitClicked);
  connect(m_model, &QStandardItemModel::itemChanged, this, &ClassPathEditorWidget::onModelItemChanged);

  loadFromService();
}

ClassPathEditorWidget::~ClassPathEditorWidget() = default;

void ClassPathEditorWidget::onAddPathClicked() {
  const QString filePath =
      QFileDialog::getOpenFileName(this, "Select SQLite DB", "", "SQLite (*.db *.sqlite *.sqlite3);;All Files (*)");
  if (filePath.isEmpty()) {
    return;
  }

  auto *pathItem = new QStandardItem(QDir::cleanPath(filePath));
  auto *activeItem = new QStandardItem();
  activeItem->setCheckable(true);
  activeItem->setCheckState(Qt::Unchecked);

  m_model->appendRow({pathItem, activeItem});
  if (m_model->rowCount() == 1) {
    setActiveRow(0);
  }
}

void ClassPathEditorWidget::onDeletePathClicked() {
  const QModelIndex current = ui->tableDBPath->currentIndex();
  if (!current.isValid()) {
    return;
  }

  const int row = current.row();
  m_model->removeRow(row);
  if (activeRow() < 0 && m_model->rowCount() > 0) {
    setActiveRow(0);
  }
}

void ClassPathEditorWidget::onNewDbClicked() {
  const QString filePath =
      QFileDialog::getSaveFileName(this, "Create New SQLite DB", "", "SQLite (*.db *.sqlite *.sqlite3);;All Files (*)");
  if (filePath.isEmpty()) {
    return;
  }

  QString error;
  if (!m_service->createEmptyDatabase(filePath, &error)) {
    showError(error);
    return;
  }

  auto *pathItem = new QStandardItem(QDir::cleanPath(filePath));
  auto *activeItem = new QStandardItem();
  activeItem->setCheckable(true);
  activeItem->setCheckState(Qt::Unchecked);
  m_model->appendRow({pathItem, activeItem});
  setActiveRow(m_model->rowCount() - 1);
}

void ClassPathEditorWidget::onApplyClicked() {
  applyChanges();
}

void ClassPathEditorWidget::onOkClicked() {
  if (applyChanges()) {
    // If hosted in an MDI subwindow, close the subwindow to remove empty placeholder
    if (auto *sub = qobject_cast<QMdiSubWindow *>(parentWidget())) {
      sub->close();
      sub->deleteLater();
    } else {
      close();
    }
  }
}

void ClassPathEditorWidget::onExitClicked() {
  if (auto *sub = qobject_cast<QMdiSubWindow *>(parentWidget())) {
    sub->close();
    sub->deleteLater();
  } else {
    close();
  }
}

bool ClassPathEditorWidget::applyChanges() {
  QStringList paths;
  for (int row = 0; row < m_model->rowCount(); ++row) {
    const QString path = m_model->item(row, 0)->text().trimmed();
    if (!path.isEmpty()) {
      paths.push_back(path);
    }
  }

  if (paths.isEmpty()) {
    showError("At least one SQL path is required.");
    return false;
  }

  int selectedActiveRow = activeRow();
  if (selectedActiveRow < 0) {
    selectedActiveRow = 0;
    setActiveRow(0);
  }

  QString error;
  if (!m_service->setDatabasePaths(paths, selectedActiveRow, &error)) {
    showError(error);
    return false;
  }

  loadFromService();
  return true;
}

void ClassPathEditorWidget::onModelItemChanged(QStandardItem *item) {
  if (m_blockingModelChanged || !item) {
    return;
  }

  if (item->column() == 1 && item->isCheckable() && item->checkState() == Qt::Checked) {
    setActiveRow(item->row());
  }
}

int ClassPathEditorWidget::activeRow() const {
  for (int row = 0; row < m_model->rowCount(); ++row) {
    QStandardItem *activeItem = m_model->item(row, 1);
    if (activeItem && activeItem->isCheckable() && activeItem->checkState() == Qt::Checked) {
      return row;
    }
  }
  return -1;
}

void ClassPathEditorWidget::setActiveRow(int row) {
  m_blockingModelChanged = true;
  for (int i = 0; i < m_model->rowCount(); ++i) {
    QStandardItem *activeItem = m_model->item(i, 1);
    if (!activeItem) {
      continue;
    }
    activeItem->setCheckable(true);
    activeItem->setCheckState(i == row ? Qt::Checked : Qt::Unchecked);
  }
  m_blockingModelChanged = false;
}

void ClassPathEditorWidget::loadFromService() {
  m_blockingModelChanged = true;
  m_model->clear();
  m_model->setHorizontalHeaderLabels({"SQLite Path", "Active"});

  const QStringList paths = m_service->databasePaths();
  const QString activePath = QDir::cleanPath(m_service->activeDatabasePath());

  for (int i = 0; i < paths.size(); ++i) {
    const QString path = QDir::cleanPath(paths.at(i));
    auto *pathItem = new QStandardItem(path);
    auto *activeItem = new QStandardItem();
    activeItem->setCheckable(true);
    activeItem->setCheckState(path == activePath ? Qt::Checked : Qt::Unchecked);
    m_model->appendRow({pathItem, activeItem});
  }

  if (activeRow() < 0 && m_model->rowCount() > 0) {
    setActiveRow(0);
  }

  m_blockingModelChanged = false;
}

void ClassPathEditorWidget::showError(const QString &errorText) const {
  if (!errorText.isEmpty()) {
    QMessageBox::warning(const_cast<ClassPathEditorWidget *>(this), "Path Editor", errorText);
  }
}
