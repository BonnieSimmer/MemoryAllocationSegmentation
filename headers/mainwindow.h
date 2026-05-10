//
// Created by bonniesimmer on 4/29/26.
//

#ifndef MEMORYALLOCATIONPROJECT_MAINWINDOW_H
#define MEMORYALLOCATIONPROJECT_MAINWINDOW_H

#include <QApplication>
#include <QMainWindow>
#include <QGraphicsScene>
#include <qlistwidget.h>

QT_BEGIN_NAMESPACE

namespace Ui {
    class MainWindow;
}

QT_END_NAMESPACE

struct Segment {
    QString name;
    int size;
    int baseAddress = -1;
};

struct Process {
    QString name;
    QList<Segment> segments;
};

struct Hole {
    int startAddress;
    int size;
};

struct AllocatedBlock {
    int startAddress;
    int size;
    QString processName;
    QString segmentName;
};

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    ~MainWindow() override;

private slots:
    void on_btnSetMemory_clicked();
    void on_btnAddHole_clicked();
    void on_btnAddSegment_clicked();
    void on_btnAllocate_clicked();
    void on_btnDeallocate_clicked();
    void on_comboViewSegmentTable_currentTextChanged(const QString &processName);
    void on_listCurrentSegments_itemDoubleClicked(QListWidgetItem *item);

private:
    Ui::MainWindow *ui;
    QGraphicsScene *scene;

    // State Variables
    int totalMemorySize;
    QList<Hole> freeHoles;
    QList<AllocatedBlock> allocatedBlocks;
    QMap<QString, Process> allocatedProcesses;

    // Draft state for the process currently being built in the UI
    Process currentDraftProcess;

    // Core Logic
    bool allocateProcess(Process p, int algorithmType); // 0: First-Fit, 1: Best-Fit
    void mergeHoles();

    // UI Updaters
    void updateTables();
    void drawMemoryLayout();
    static QColor getColorForProcess(const QString& processName);
};


#endif //MEMORYALLOCATIONPROJECT_MAINWINDOW_H
