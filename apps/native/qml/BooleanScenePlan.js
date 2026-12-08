function planBooleanCommit(instances, firstInstanceId, consumedInstanceIds, resultGeometryKey, operation) {
    const rows = instances.map(row => Object.assign({}, row))
    const firstIndex = rows.findIndex(row => row.instanceId === firstInstanceId)
    if (firstIndex < 0)
        return { error: "The active input no longer exists." }

    const consumedIds = []
    for (const id of consumedInstanceIds) {
        if (id !== firstInstanceId && consumedIds.indexOf(id) < 0)
            consumedIds.push(id)
    }
    const removeIndices = []
    const removedGeometryKeys = []
    for (const id of consumedIds) {
        const index = rows.findIndex(row => row.instanceId === id)
        if (index < 0)
            return { error: "An input object changed before the operation could be committed." }
        removeIndices.push(index)
        removedGeometryKeys.push(rows[index].geometryKey)
    }

    const replacementRow = Object.assign({}, rows[firstIndex], {
        geometryKey: resultGeometryKey,
        name: `${rows[firstIndex].name} - ${operation}`,
        piece: "derived",
        offsetX: 0, offsetY: 0, offsetZ: 0,
        rotationX: 0, rotationY: 0, rotationZ: 0,
        scaleX: 1, scaleY: 1, scaleZ: 1
    })
    removeIndices.sort((left, right) => right - left)
    return {
        replacementIndex: firstIndex,
        replacementRow: replacementRow,
        removeIndices: removeIndices,
        removedGeometryKeys: removedGeometryKeys,
        selectedInstanceId: firstInstanceId
    }
}

if (typeof module !== "undefined")
    module.exports = { planBooleanCommit }
