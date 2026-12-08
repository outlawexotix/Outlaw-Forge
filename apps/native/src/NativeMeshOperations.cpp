#include "NativeMeshOperations.h"

#include <QMetaObject>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentRun>

NativeMeshOperations::NativeMeshOperations(QObject *parent)
    : QObject(parent)
{
    connect(&m_watcher, &QFutureWatcher<MeshOperationResult>::finished,
            this, &NativeMeshOperations::complete);
}

NativeMeshOperations::~NativeMeshOperations()
{
    cancel();
    m_watcher.waitForFinished();
}

bool NativeMeshOperations::begin(
    MeshGeometry *output,
    const std::function<MeshOperationResult(const std::atomic_bool *, const MeshOperationProgress &)> &operation)
{
    if (m_busy || !output)
        return false;

    m_output = output;
    m_cancelRequested = std::make_shared<std::atomic_bool>(false);
    m_busy = true;
    m_progress = 0;
    m_stage = tr("Preparing mesh operation...");
    emit changed();

    const auto cancel = m_cancelRequested;
    QPointer<NativeMeshOperations> self(this);
    auto future = QtConcurrent::run([operation, cancel, self] {
        const MeshOperationProgress progress = [self](int value, const QString &stage) {
            if (!self)
                return;
            QMetaObject::invokeMethod(self, [self, value, stage] {
                if (self)
                    self->setProgress(value, stage);
            }, Qt::QueuedConnection);
        };
        try {
            return operation(cancel.get(), progress);
        } catch (const std::exception &exception) {
            return MeshOperationResult{
                QVariantMap{{QStringLiteral("error"),
                             QStringLiteral("Mesh operation failed: %1").arg(QString::fromUtf8(exception.what()))}}};
        } catch (...) {
            return MeshOperationResult{
                QVariantMap{{QStringLiteral("error"), QStringLiteral("Mesh operation failed unexpectedly.")}}};
        }
    });
    m_watcher.setFuture(future);
    return true;
}

bool NativeMeshOperations::simplify(MeshGeometry *source, MeshGeometry *output,
                                    double targetReductionPercent)
{
    if (!source || !source->loaded() || !output || source == output)
        return false;
    const MeshGeometrySnapshot input = source->snapshot();
    return begin(output, [input, targetReductionPercent](const std::atomic_bool *cancel,
                                                         const MeshOperationProgress &progress) {
        return MeshGeometry::simplifySnapshot(input, targetReductionPercent, cancel, progress);
    });
}

bool NativeMeshOperations::boolean(MeshGeometry *first, MeshGeometry *second, MeshGeometry *output,
                                   const QString &operation,
                                   const QVector3D &firstOffsetMm, const QVector3D &firstRotationDeg,
                                   const QVector3D &firstScale,
                                   const QVector3D &secondOffsetMm, const QVector3D &secondRotationDeg,
                                   const QVector3D &secondScale)
{
    if (!first || !first->loaded() || !second || !second->loaded()
        || !output || first == output || second == output)
        return false;
    const MeshGeometrySnapshot firstInput = first->snapshot();
    const MeshGeometrySnapshot secondInput = second->snapshot();
    return begin(output, [firstInput, secondInput, operation,
                          firstOffsetMm, firstRotationDeg, firstScale,
                          secondOffsetMm, secondRotationDeg, secondScale](
                             const std::atomic_bool *cancel,
                             const MeshOperationProgress &progress) {
        return MeshGeometry::booleanSnapshots(firstInput, secondInput, operation,
            firstOffsetMm, firstRotationDeg, firstScale,
            secondOffsetMm, secondRotationDeg, secondScale, cancel, progress);
    });
}

void NativeMeshOperations::cancel()
{
    if (!m_busy || !m_cancelRequested)
        return;
    m_cancelRequested->store(true, std::memory_order_relaxed);
    m_stage = tr("Cancelling after the current geometry step...");
    emit changed();
}

void NativeMeshOperations::setProgress(int value, const QString &stage)
{
    if (!m_busy)
        return;
    m_progress = qBound(0, value, 100);
    m_stage = stage;
    emit changed();
}

void NativeMeshOperations::complete()
{
    MeshOperationResult computed = m_watcher.result();
    QVariantMap report = computed.report;
    if (computed.cancelled || (m_cancelRequested && m_cancelRequested->load(std::memory_order_relaxed))) {
        report = {{QStringLiteral("cancelled"), true},
                  {QStringLiteral("message"), QStringLiteral("Mesh operation cancelled. No scene changes were applied.")}};
    } else if (!report.contains(QStringLiteral("error"))) {
        if (!m_output) {
            report = {{QStringLiteral("error"), QStringLiteral("The result mesh is no longer available.")}};
        } else if (!m_output->installComputedGeometry(computed.trianglePoints,
                                                       computed.sourceName, computed.format)) {
            report = {{QStringLiteral("error"), QStringLiteral("Could not install the computed mesh result.")}};
        } else {
            report.insert(QStringLiteral("revisionId"), m_output->revisionId());
        }
    }

    m_busy = false;
    m_progress = report.value(QStringLiteral("cancelled")).toBool() ? 0 : 100;
    m_stage = report.value(QStringLiteral("cancelled")).toBool()
        ? tr("Operation cancelled")
        : (report.contains(QStringLiteral("error")) ? tr("Operation failed") : tr("Operation complete"));
    m_cancelRequested.reset();
    m_output.clear();
    emit changed();
    emit finished(report);
}
