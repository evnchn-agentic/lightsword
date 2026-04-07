/**
 * LightSword ARM64 Assembler — encodes ARM64 instructions to hex
 * Supports a subset of ARMv8-A instructions sufficient for basic programs.
 *
 * Usage:
 *   const asm = new ARM64Assembler();
 *   asm.mov(0, 42);        // mov x0, #42
 *   asm.ret();             // ret
 *   const hex = asm.toHex(); // "400580D2C0035FD6"
 *   const result = await jitExec(hex); // 42
 */

class ARM64Assembler {
    constructor() {
        this.instructions = [];
        this.labels = {};      // label -> instruction index
        this.fixups = [];      // {index, label, type}
    }

    _emit(inst) {
        this.instructions.push(inst >>> 0);
        return this;
    }

    // Encode register: 0-30 = x0-x30, 31 = xzr/sp
    _reg(r) {
        if (typeof r === 'string') {
            if (r === 'sp') return 31;
            if (r === 'xzr' || r === 'wzr') return 31;
            const m = r.match(/^[xw](\d+)$/);
            if (m) return parseInt(m[1]);
        }
        return r & 31;
    }

    // === Data Processing ===

    /** MOV Xd, #imm16 */
    mov(rd, imm) {
        rd = this._reg(rd);
        if (typeof imm === 'number' && imm >= 0 && imm <= 0xFFFF) {
            // MOVZ Xd, #imm, LSL #0
            return this._emit(0xD2800000 | (imm << 5) | rd);
        }
        throw new Error(`mov: unsupported immediate ${imm}`);
    }

    /** MOVZ Xd, #imm16, LSL #shift (shift: 0,16,32,48) */
    movz(rd, imm, shift = 0) {
        rd = this._reg(rd);
        const hw = shift / 16;
        return this._emit(0xD2800000 | (hw << 21) | ((imm & 0xFFFF) << 5) | rd);
    }

    /** MOVK Xd, #imm16, LSL #shift */
    movk(rd, imm, shift = 0) {
        rd = this._reg(rd);
        const hw = shift / 16;
        return this._emit(0xF2800000 | (hw << 21) | ((imm & 0xFFFF) << 5) | rd);
    }

    /** MOV Xd, Xn (alias for ORR Xd, XZR, Xn) */
    movr(rd, rn) {
        rd = this._reg(rd); rn = this._reg(rn);
        return this._emit(0xAA0003E0 | (rn << 16) | rd);
    }

    /** ADD Xd, Xn, Xm */
    add(rd, rn, rm) {
        rd = this._reg(rd); rn = this._reg(rn); rm = this._reg(rm);
        return this._emit(0x8B000000 | (rm << 16) | (rn << 5) | rd);
    }

    /** ADD Xd, Xn, #imm12 */
    addi(rd, rn, imm) {
        rd = this._reg(rd); rn = this._reg(rn);
        return this._emit(0x91000000 | ((imm & 0xFFF) << 10) | (rn << 5) | rd);
    }

    /** SUB Xd, Xn, Xm */
    sub(rd, rn, rm) {
        rd = this._reg(rd); rn = this._reg(rn); rm = this._reg(rm);
        return this._emit(0xCB000000 | (rm << 16) | (rn << 5) | rd);
    }

    /** SUB Xd, Xn, #imm12 */
    subi(rd, rn, imm) {
        rd = this._reg(rd); rn = this._reg(rn);
        return this._emit(0xD1000000 | ((imm & 0xFFF) << 10) | (rn << 5) | rd);
    }

    /** SUBS Xd, Xn, #imm12 (sets flags) */
    subsi(rd, rn, imm) {
        rd = this._reg(rd); rn = this._reg(rn);
        return this._emit(0xF1000000 | ((imm & 0xFFF) << 10) | (rn << 5) | rd);
    }

    /** SUBS Xd, Xn, Xm */
    subs(rd, rn, rm) {
        rd = this._reg(rd); rn = this._reg(rn); rm = this._reg(rm);
        return this._emit(0xEB000000 | (rm << 16) | (rn << 5) | rd);
    }

    /** MUL Xd, Xn, Xm */
    mul(rd, rn, rm) {
        rd = this._reg(rd); rn = this._reg(rn); rm = this._reg(rm);
        return this._emit(0x9B007C00 | (rm << 16) | (rn << 5) | rd);
    }

    /** AND Xd, Xn, Xm */
    and(rd, rn, rm) {
        rd = this._reg(rd); rn = this._reg(rn); rm = this._reg(rm);
        return this._emit(0x8A000000 | (rm << 16) | (rn << 5) | rd);
    }

    /** ORR Xd, Xn, Xm */
    orr(rd, rn, rm) {
        rd = this._reg(rd); rn = this._reg(rn); rm = this._reg(rm);
        return this._emit(0xAA000000 | (rm << 16) | (rn << 5) | rd);
    }

    /** EOR Xd, Xn, Xm (XOR) */
    eor(rd, rn, rm) {
        rd = this._reg(rd); rn = this._reg(rn); rm = this._reg(rm);
        return this._emit(0xCA000000 | (rm << 16) | (rn << 5) | rd);
    }

    /** LSL Xd, Xn, Xm */
    lsl(rd, rn, rm) {
        rd = this._reg(rd); rn = this._reg(rn); rm = this._reg(rm);
        return this._emit(0x9AC02000 | (rm << 16) | (rn << 5) | rd);
    }

    /** LSR Xd, Xn, Xm */
    lsr(rd, rn, rm) {
        rd = this._reg(rd); rn = this._reg(rn); rm = this._reg(rm);
        return this._emit(0x9AC02400 | (rm << 16) | (rn << 5) | rd);
    }

    /** CMP Xn, Xm (alias for SUBS XZR, Xn, Xm) */
    cmp(rn, rm) {
        return this.subs(31, rn, rm);
    }

    /** CMP Xn, #imm12 */
    cmpi(rn, imm) {
        return this.subsi(31, rn, imm);
    }

    // === Branches ===

    /** Label — marks current position */
    label(name) {
        this.labels[name] = this.instructions.length;
        return this;
    }

    /** B label (unconditional branch) */
    b(label) {
        this.fixups.push({ index: this.instructions.length, label, type: 'b' });
        return this._emit(0x14000000); // placeholder
    }

    /** B.cond label */
    bcond(cond, label) {
        const conds = { eq:0, ne:1, cs:2, hs:2, cc:3, lo:3, mi:4, pl:5, vs:6, vc:7,
                        hi:8, ls:9, ge:10, lt:11, gt:12, le:13, al:14 };
        const c = typeof cond === 'string' ? conds[cond] : cond;
        this.fixups.push({ index: this.instructions.length, label, type: 'bcond', cond: c });
        return this._emit(0x54000000 | c); // placeholder
    }

    /** B.NE label (shorthand) */
    bne(label) { return this.bcond('ne', label); }
    beq(label) { return this.bcond('eq', label); }
    blt(label) { return this.bcond('lt', label); }
    bgt(label) { return this.bcond('gt', label); }
    bge(label) { return this.bcond('ge', label); }
    ble(label) { return this.bcond('le', label); }

    /** BL label (branch with link — function call) */
    bl(label) {
        this.fixups.push({ index: this.instructions.length, label, type: 'bl' });
        return this._emit(0x94000000);
    }

    /** RET (return to LR) */
    ret() {
        return this._emit(0xD65F03C0);
    }

    /** NOP */
    nop() {
        return this._emit(0xD503201F);
    }

    /** STP X29, X30, [SP, #-16]! (push frame pointer + link register) */
    pushFrame() {
        return this._emit(0xA9BF7BFD); // stp x29, x30, [sp, #-16]!
    }

    /** LDP X29, X30, [SP], #16 (pop frame pointer + link register) */
    popFrame() {
        return this._emit(0xA8C17BFD); // ldp x29, x30, [sp], #16
    }

    // === Resolve labels and produce hex ===

    _resolveFixups() {
        for (const f of this.fixups) {
            const target = this.labels[f.label];
            if (target === undefined) throw new Error(`Undefined label: ${f.label}`);
            const offset = target - f.index; // in instructions

            switch (f.type) {
                case 'b': // B imm26
                    this.instructions[f.index] = 0x14000000 | (offset & 0x3FFFFFF);
                    break;
                case 'bl': // BL imm26
                    this.instructions[f.index] = 0x94000000 | (offset & 0x3FFFFFF);
                    break;
                case 'bcond': // B.cond imm19
                    this.instructions[f.index] = 0x54000000 | ((offset & 0x7FFFF) << 5) | f.cond;
                    break;
            }
        }
    }

    /** Get hex string of all instructions */
    toHex() {
        this._resolveFixups();
        return this.instructions.map(inst => {
            // Little-endian: byte 0 is least significant
            const b0 = inst & 0xFF;
            const b1 = (inst >> 8) & 0xFF;
            const b2 = (inst >> 16) & 0xFF;
            const b3 = (inst >> 24) & 0xFF;
            return [b0, b1, b2, b3].map(b => b.toString(16).padStart(2, '0')).join('');
        }).join('').toUpperCase();
    }

    /** Get instruction count */
    get length() { return this.instructions.length; }

    /** Reset assembler */
    reset() {
        this.instructions = [];
        this.labels = {};
        this.fixups = [];
        return this;
    }
}
