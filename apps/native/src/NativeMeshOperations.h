#pragma once

#include "MeshGeometry.h"

#include <QFutureWatcher>
#include <QObject>
#include <QPointer>
#include <memory>

class NativeMeshOperations final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(int progress READ progress NOTIFY changed)
    Q_PROPERTY(QString stage READ stage NOTIFY changed)

public:
    explicit NativeMeshOperations(QObject *parent = nullptr);
    ~NativeMeshOperations() override;

    bool busy() const { return m_busy; }
    int progress() const { return m_progress; }
    QString stage() const { return m_stage; }

    Q_INVOKABLE bool simplify(MeshGeometry *source, MeshGeometry *output, double targetReductionPercent);
    Q_INVOKABLE bool boolean(MeshGeometry *first, MeshGeometry *second, MeshGeometry *output,
                             const QString &operation,
                             const QVector3D &firstOffsetMm, const QVector3D &firstRotationDeg,
                             const QVector3D &firstScale,
                             const QVector3D &secondOffsetMm, const QVector3D &secondRotationDeg,
                             const QVector3D &secondScale);
    Q_INVOKABLE void cancel();

signals:
    void changed();
    void finished(const QVariantMap &result);

private:
    bool begin(MeshGeometry *output, const std::function<MeshOperationResult(
        const std::atomic_bool *, const MeshOperationProgress &)> &operation);
    void setProgress(int value, const QString &stage);
    void complete();

    QFutureWatcher<MeshOperationResult> m_watcher;
    QPointer<MeshGeometry> m_output;
    std::shared_ptr<std::atomic_bool> m_cancelRequested;
    bool m_busy = false;
    int m_progress = 0;
    QString m_stage;
};
