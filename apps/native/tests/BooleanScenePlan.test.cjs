const assert = require("node:assert/strict")
const test = require("node:test")
const { planBooleanCommit } = require("../qml/BooleanScenePlan.js")

function instance(instanceId, geometryKey, name) {
    return {
        instanceId,
        geometryKey,
        name,
        piece: "main",
        sourceUrl: `${name}.stl`,
        offsetX: 10,
        offsetY: 20,
        offsetZ: 30,
        rotationX: 4,
        rotationY: 5,
        rotationZ: 6,
        scaleX: 2,
        scaleY: 3,
        scaleZ: 4,
        instanceVisible: true
    }
}

test("Boolean commit replaces the active row and consumes each selected input once", () => {
    const rows = [
        instance("active", "source-a", "Base"),
        instance("unselected", "source-b", "Keep me"),
        instance("operand-1", "source-c", "Operand one"),
        instance("operand-2", "source-d", "Operand two")
    ]

    const plan = planBooleanCommit(rows, "active", ["operand-1", "operand-2"], "boolean-result", "Union")

    assert.equal(plan.error, undefined)
    assert.equal(plan.replacementIndex, 0)
    assert.equal(plan.replacementRow.instanceId, "active")
    assert.equal(plan.replacementRow.geometryKey, "boolean-result")
    assert.equal(plan.replacementRow.name, "Base - Union")
    assert.equal(plan.replacementRow.piece, "derived")
    assert.deepEqual(plan.removeIndices, [3, 2])
    assert.deepEqual(plan.removedGeometryKeys, ["source-c", "source-d"])

    const committedRows = rows.map((row, index) => index === plan.replacementIndex ? plan.replacementRow : row)
    for (const index of plan.removeIndices)
        committedRows.splice(index, 1)

    assert.deepEqual(committedRows.map(row => row.instanceId), ["active", "unselected"])
    assert.equal(committedRows[0].offsetX, 0)
    assert.equal(committedRows[0].scaleX, 1)
    assert.equal(committedRows[1], rows[1])
})

test("Boolean commit rejects a stale operand before returning scene mutations", () => {
    const plan = planBooleanCommit(
        [instance("active", "source-a", "Base")],
        "active",
        ["removed-operand"],
        "boolean-result",
        "Difference"
    )

    assert.match(plan.error, /changed before the operation/)
    assert.equal(plan.replacementRow, undefined)
    assert.deepEqual(plan.removeIndices, undefined)
})
