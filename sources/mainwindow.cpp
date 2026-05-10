//
// Created by bonniesimmer on 4/29/26.
//

#include "../headers/mainwindow.h"
#include "ui_mainwindow.h"
#include <QMessageBox>
#include <QGraphicsRectItem>
#include <QBrush>
#include <QPen>
#include <algorithm>

using namespace std;

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow), totalMemorySize(1000) {
    ui->setupUi(this);

    scene = new QGraphicsScene(this);
    ui->graphicsMemoryView->setScene(scene);

    ui->tableFreeHoles->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tableAllocated->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tableSegments->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
}

MainWindow::~MainWindow() {
    delete ui;
}

void MainWindow::on_btnSetMemory_clicked() {
    totalMemorySize = ui->spinTotalMemory->value();
    freeHoles.clear();
    allocatedBlocks.clear();
    allocatedProcesses.clear();
    ui->comboAllocatedProcesses->clear();
    ui->comboViewSegmentTable->clear();
    updateTables();
    drawMemoryLayout();
    QMessageBox::information(this, "Success", "Memory initialized to " + QString::number(totalMemorySize));
}

void MainWindow::on_btnAddHole_clicked()
{
    int start = ui->spinHoleStart->value();
    int size = ui->spinHoleSize->value();
    int end = start + size;

    if (end > totalMemorySize) {
        QMessageBox::warning(this, "Error", "Hole exceeds total memory size.");
        return;
    }

    for (const Hole &h : freeHoles) {
        int hEnd = h.startAddress + h.size;
        
        if (max(start, h.startAddress) < min(end, hEnd)) {
            QMessageBox::warning(this, "Error", "This hole overlaps with an existing free hole.");
            return;
        }
    }
    for (const AllocatedBlock &b : allocatedBlocks) {
        int bEnd = b.startAddress + b.size;
        
        if (max(start, b.startAddress) < min(end, bEnd)) {
            QMessageBox::warning(this, "Error", "This hole overlaps with an already allocated segment.");
            return;
        }
    }

    freeHoles.append({start, size});
    mergeHoles();
    updateTables();
    drawMemoryLayout();
}

void MainWindow::on_btnAddSegment_clicked() {
    QString pName = ui->lineProcessName->text().trimmed();
    QString sName = ui->lineSegmentName->text().trimmed();
    int size = ui->spinSegmentSize->value();

    if (pName.isEmpty() || sName.isEmpty() || size <= 0) {
        QMessageBox::warning(this, "Error", "Invalid segment details.");
        return;
    }

    currentDraftProcess.name = pName;
    currentDraftProcess.segments.append({sName, size, -1});

    ui->listCurrentSegments->addItem(sName + " (" + QString::number(size) + ")");
    ui->lineSegmentName->clear();
    ui->spinSegmentSize->setValue(0);
}

void MainWindow::on_btnAllocate_clicked() {
    if (currentDraftProcess.segments.isEmpty()) {
         QMessageBox::warning(this, "Error", "No segments defined for process.");
         return;
    }

    if (allocatedProcesses.contains(currentDraftProcess.name)) {
        QMessageBox::warning(this, "Error", "Process name already exists.");
        return;
    }

    int algoIndex = ui->comboAlgorithm->currentIndex(); // 0 first fit, 1 best fit

    if (allocateProcess(currentDraftProcess, algoIndex)) {
        ui->comboAllocatedProcesses->addItem(currentDraftProcess.name);
        ui->comboViewSegmentTable->addItem(currentDraftProcess.name);

        // Reset draft
        currentDraftProcess.segments.clear();
        ui->listCurrentSegments->clear();
        ui->lineProcessName->clear();

        updateTables();
        drawMemoryLayout();
    }
}

bool MainWindow::allocateProcess(Process p, int algorithmType){
    // copy state for rollback if a segment fails
    QList<Hole> tempHoles = freeHoles;
    QList<AllocatedBlock> tempBlocks = allocatedBlocks;

    for (int i = 0; i < p.segments.size(); ++i) {
        Segment &seg = p.segments[i];
        int selectedHoleIndex = -1;
        int minSizeDifference = INT_MAX;

        for (int j = 0; j < tempHoles.size(); ++j) {
            if (tempHoles[j].size >= seg.size) {
                if (algorithmType == 0) {
                    // first fit: pick the first available
                    selectedHoleIndex = j;
                    break;
                }
                // best fit: pick the tightest fit
                int diff = tempHoles[j].size - seg.size;
                if (diff < minSizeDifference) {
                    minSizeDifference = diff;
                    selectedHoleIndex = j;
                }
            }
        }

        if (selectedHoleIndex != -1) {
            // allocate segment
            seg.baseAddress = tempHoles[selectedHoleIndex].startAddress;
            tempBlocks.append({seg.baseAddress, seg.size, p.name, seg.name});

            // adjust hole
            tempHoles[selectedHoleIndex].startAddress += seg.size;
            tempHoles[selectedHoleIndex].size -= seg.size;

            if (tempHoles[selectedHoleIndex].size == 0) {
                tempHoles.removeAt(selectedHoleIndex);
            }
        } else {
            // segment doesn't fit
            QMessageBox::critical(this, "Allocation Failed",
                "Process " + p.name + " does not fit. Segment '" + seg.name + "' could not be allocated.");
            return false;
        }
    }

    // commit transaction
    freeHoles = tempHoles;
    allocatedBlocks = tempBlocks;
    allocatedProcesses.insert(p.name, p);
    return true;
}

void MainWindow::on_btnDeallocate_clicked() {
    QString pName = ui->comboAllocatedProcesses->currentText();
    if (pName.isEmpty()) return;

    // remove from active tracking
    allocatedProcesses.remove(pName);

    // convert blocks back to holes
    QMutableListIterator<AllocatedBlock> i(allocatedBlocks);
    while (i.hasNext()) {
        if (i.next().processName == pName) {
            freeHoles.append({i.value().startAddress, i.value().size});
            i.remove();
        }
    }

    mergeHoles();

    // update lists
    int index = ui->comboAllocatedProcesses->findText(pName);
    if (index >= 0) {
        ui->comboAllocatedProcesses->removeItem(index);
        ui->comboViewSegmentTable->removeItem(index);
    }

    updateTables();
    drawMemoryLayout();
}

// adjacent hole compaction logic
void MainWindow::mergeHoles() {
    if (freeHoles.isEmpty()) return;

    // sort holes by starting address
    ranges::sort(freeHoles, [](const Hole& a, const Hole& b) {
        return a.startAddress < b.startAddress;
    });

    for (int i = 0; i < freeHoles.size() - 1; ) {
        if (freeHoles[i].startAddress + freeHoles[i].size == freeHoles[i+1].startAddress) {
            freeHoles[i].size += freeHoles[i+1].size;
            freeHoles.removeAt(i + 1);
        } else {
            i++;
        }
    }
}

void MainWindow::updateTables() {
    // free holes table
    int freeSize = static_cast<int>(freeHoles.size());
    ui->tableFreeHoles->setRowCount(freeSize);
    for (int i = 0; i < freeSize; ++i) {
        ui->tableFreeHoles->setItem(i, 0, new QTableWidgetItem(QString::number(freeHoles[i].startAddress)));
        ui->tableFreeHoles->setItem(i, 1, new QTableWidgetItem(QString::number(freeHoles[i].size)));
    }

    // allocated table
    int allocSize = static_cast<int>(allocatedBlocks.size());
    ui->tableAllocated->setRowCount(allocSize);
    for (int i = 0; i < allocSize; ++i) {
        ui->tableAllocated->setItem(i, 0, new QTableWidgetItem(QString::number(allocatedBlocks[i].startAddress)));
        ui->tableAllocated->setItem(i, 1, new QTableWidgetItem(QString::number(allocatedBlocks[i].size)));
        ui->tableAllocated->setItem(i, 2, new QTableWidgetItem(allocatedBlocks[i].processName));
        ui->tableAllocated->setItem(i, 3, new QTableWidgetItem(allocatedBlocks[i].segmentName));
    }
}

void MainWindow::on_comboViewSegmentTable_currentTextChanged(const QString &processName){
    ui->tableSegments->setRowCount(0);
    if (!allocatedProcesses.contains(processName)) return;

    Process p = allocatedProcesses[processName];
    int segSize = static_cast<int>(p.segments.size());
    ui->tableSegments->setRowCount(segSize);

    for (int i = 0; i < segSize; ++i) {
        ui->tableSegments->setItem(i, 0, new QTableWidgetItem(p.segments[i].name));
        ui->tableSegments->setItem(i, 1, new QTableWidgetItem(QString::number(p.segments[i].baseAddress)));
        ui->tableSegments->setItem(i, 2, new QTableWidgetItem(QString::number(p.segments[i].size)));
    }
}

QColor MainWindow::getColorForProcess(const QString& processName) {
    size_t hash = qHash(processName);
    int h = static_cast<int>(hash % 360);
    return QColor::fromHsv(h, 180, 200);
}

void MainWindow::drawMemoryLayout() {
    scene->clear();

    int drawWidth = 200;
    int scaleFactor = qMax(1, totalMemorySize / 500);

    // qreal to prevent precision loss warnings
    qreal scaledTotalMem = static_cast<qreal>(totalMemorySize) / scaleFactor;

    scene->addRect(0, 0, drawWidth, scaledTotalMem, QPen(Qt::black), QBrush(Qt::darkGray));

    for (const Hole &h : freeHoles) {
        qreal yPos = static_cast<qreal>(h.startAddress) / scaleFactor;
        qreal height = static_cast<qreal>(h.size) / scaleFactor;

        scene->addRect(0, yPos, drawWidth, height, QPen(Qt::black), QBrush(Qt::lightGray));

        QGraphicsTextItem *text = scene->addText("Free (" + QString::number(h.size) + ")");
        text->setPos(10, yPos + 2);
    }

    for (const AllocatedBlock &b : allocatedBlocks) {
        qreal yPos = static_cast<qreal>(b.startAddress) / scaleFactor;
        qreal height = static_cast<qreal>(b.size) / scaleFactor;

        scene->addRect(0, yPos, drawWidth, height, QPen(Qt::black), QBrush(getColorForProcess(b.processName)));

        QGraphicsTextItem *text = scene->addText(b.processName + " : " + b.segmentName);
        text->setPos(10, yPos + 2);
    }
}

void MainWindow::on_listCurrentSegments_itemDoubleClicked(const QListWidgetItem *item) {
    int row = ui->listCurrentSegments->row(item);
    currentDraftProcess.segments.removeAt(row);
    delete ui->listCurrentSegments->takeItem(row);
}
