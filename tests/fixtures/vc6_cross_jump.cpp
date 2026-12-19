// VC6 SP3 /O2 cross-jumping (tail merging) probes for docs/compiler/CROSS_JUMP.md.
// tests/test_vc6_cross_jump.py compiles this file with the build's profile and
// checks which copy of each duplicated tail survives. h(k) marks the arm a copy
// belongs to; g(7) and u(g, 4) are the duplicated tails.
extern void h(int);
extern void g(int);
extern int t(int);
extern int u(int, int);
extern int dev(void);
extern int gs;

// Early returns with the function's own return value: no copy is merged.
int SameValueReturns(int a) {
    if (t(a)) { h(1); g(7); return -1; }
    if (t(a + 1)) { h(2); g(7); return -1; }
    h(3); g(7); return -1;
}

// Early returns with another value than the final one: the earlier copies
// jump forward into the last.
int OtherValueReturns(int a) {
    if (t(a)) { h(1); g(7); return -1; }
    if (t(a + 1)) { h(2); g(7); return -1; }
    h(3); return 0;
}

// An if/else-if/else whose arms all end alike: every arm joins the last arm's copy.
void AllArmsAlike(int a) {
    if (t(a)) { h(1); g(7); }
    else if (t(a + 1)) { h(2); g(7); }
    else { h(3); g(7); }
    h(9);
}

// The last arm differs: the two alike arms are not merged with each other.
void LastArmDiffers(int a) {
    if (t(a)) { h(1); g(7); }
    else if (t(a + 1)) { h(2); g(7); }
    else { h(3); }
    h(9);
}

// A chain of `if (!call) goto failed;` cases that meet at a block with code:
// the first case keeps the call, the later ones jump back into it.
int ChainMeetsCode(int f, int g) {
    if (f == 1) { h(1); if (!u(g, 4)) goto failed; }
    else if (f == 2) { h(2); if (!u(g, 4)) goto failed; }
    else if (f == 3) { h(3); if (!u(g, 4)) goto failed; }
    else if (dev()) goto failed;
    h(9);
    return 1;
failed:
    h(0);
    return 0;
}

// The same chain followed by an explicit jump to the join: the last case
// keeps the call, the earlier ones jump forward into it.
int ChainMeetsJump(int f, int g) {
    if (!gs) {
        if (f == 1) { h(1); if (!u(g, 4)) goto failed; }
        else if (f == 2) { h(2); if (!u(g, 4)) goto failed; }
        else if (f == 3) { h(3); if (!u(g, 4)) goto failed; }
        else if (dev()) goto failed;
        goto join;
    }
join:
    h(9);
    if (t(9)) goto failed;
    return 1;
failed:
    return 0;
}

// The same chain without the jump.
int ChainNoJump(int f, int g) {
    if (!gs) {
        if (f == 1) { h(1); if (!u(g, 4)) goto failed; }
        else if (f == 2) { h(2); if (!u(g, 4)) goto failed; }
        else if (f == 3) { h(3); if (!u(g, 4)) goto failed; }
        else if (dev()) goto failed;
    }
    h(9);
    if (t(9)) goto failed;
    return 1;
failed:
    return 0;
}

// The chain's failures as `return 0`: the last case keeps the call, and
// each case keeps its own failure exit.
int ChainReturns(int f, int g) {
    if (f == 1) { h(1); if (!u(g, 4)) return 0; }
    else if (f == 2) { h(2); if (!u(g, 4)) return 0; }
    else if (f == 3) { h(3); if (!u(g, 4)) return 0; }
    else if (dev()) return 0;
    h(9);
    return 1;
}

// Two loops whose failed test returns -1, beside an end block that also
// returns -1: the loop exit joins the copy written last in the source, not
// the one laid out last. Both functions lay the o == 2 block out first.
int LoopExitSkipFirst(int a, int o, int n) {
    if (o == 0 || o == 1) {
        for (; n; n--)
            if (!t(a)) return -1;
        if (!t(a + 1)) return -1;
    } else if (o == 2) {
        while (t(a + 3)) ;
        if (t(a + 4)) return -1;
        if (t(a + 5)) return 0;
        return 1;
    }
    h(0);
    return 0;
}

int LoopExitEndFirst(int a, int o, int n) {
    if (o != 0 && o != 1) {
        if (o == 2) {
            while (t(a + 3)) ;
            if (t(a + 4)) return -1;
            if (t(a + 5)) return 0;
            return 1;
        }
    } else {
        for (; n; n--)
            if (!t(a)) return -1;
        if (!t(a + 1)) return -1;
    }
    h(0);
    return 0;
}
