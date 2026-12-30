#!/usr/bin/env python3
"""Draws the pictures for tool bars: 20 x 18 dots, 16 colours, one .IMG file for each. Needs Pillow.   icons.py [sheet.png]
Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE)"""
import math, os, struct, sys
from PIL import Image, ImageDraw
V = [0, 15, 1, 2, 4, 6, 3, 5, 7, 8, 9, 10, 12, 14, 11, 13]      # the VDI's colours in GEM's standard format


def pack(im, planes):
    b, wide = b'', (im.width + 7) // 8
    for y in range(im.height):
        for k in range(planes):
            r = [0] * wide
            for x in range(im.width):
                p = im.getpixel((x, y))
                if (V[p] if planes == 4 else p) >> k & 1:
                    r[x >> 3] |= 128 >> (x & 7)
            i = 0
            while i < wide:
                j = i
                if r[i] in (0, 255):
                    while j < wide and r[j] == r[i]:
                        j += 1
                    b += bytes([(128 if r[i] else 0) | (j - i)])
                else:
                    while j < wide and r[j] not in (0, 255):
                        j += 1
                    b += bytes([128, j - i] + r[i:j])
                i = j
    return struct.pack('>8H', 1, 8, planes, 2, 372, 372, im.width, im.height) + b


WHITE, BLACK, RED, GREEN, BLUE, CYAN, YELLOW, MAGENTA, GREY, DGREY, DRED, DGREEN, DBLUE, DCYAN, DYELLOW, DMAGENTA = range(16)
W, H = 20, 18
all = {}


def icon(f):
    im = Image.new('P', (W, H), 0)
    f(ImageDraw.Draw(im))
    all[f.__name__.upper()] = im
    return f


def paper(d, x=4, y=1, w=11, h=15):             # a sheet with a folded corner
    d.polygon([(x, y), (x + w - 4, y), (x + w, y + 4), (x + w, y + h), (x, y + h)], WHITE, BLACK)
    d.line([(x + w - 4, y), (x + w - 4, y + 4), (x + w, y + 4)], BLACK)


def lens(d):
    d.line([(11, 10), (17, 16)], BLACK, 3)
    d.ellipse([2, 1, 13, 12], CYAN, BLACK)
    d.ellipse([3, 2, 12, 11], None, DGREY)


def star(d, x, y):                              # something new
    d.line([(x - 3, y), (x + 3, y)], DYELLOW)
    d.line([(x, y - 3), (x, y + 3)], DYELLOW)
    d.rectangle([x - 1, y - 1, x + 1, y + 1], YELLOW)


def cross(d, x, y, c=GREEN):                    # a plus
    d.rectangle([x - 1, y - 4, x + 1, y + 4], c)
    d.rectangle([x - 4, y - 1, x + 4, y + 1], c)


def arrow(d, x, y, dx, dy, c=BLUE, edge=BLACK):       # its point, and where it points to
    if dx:
        d.polygon([(x, y), (x - 6 * dx, y - 5), (x - 6 * dx, y - 2), (x - 12 * dx, y - 2), (x - 12 * dx, y + 2), (x - 6 * dx, y + 2), (x - 6 * dx, y + 5)], c, edge)
    else:
        d.polygon([(x, y), (x - 5, y - 6 * dy), (x - 2, y - 6 * dy), (x - 2, y - 12 * dy), (x + 2, y - 12 * dy), (x + 2, y - 6 * dy), (x + 5, y - 6 * dy)], c, edge)


def small(d, x, y, dx, dy, c=GREEN):            # a small one
    if dx:
        d.polygon([(x, y), (x - 4 * dx, y - 4), (x - 4 * dx, y + 4)], c, c)
        d.rectangle([min(x - 4 * dx, x - 8 * dx), y - 1, max(x - 4 * dx, x - 8 * dx), y + 1], c)
    else:
        d.polygon([(x, y), (x - 4, y - 4 * dy), (x + 4, y - 4 * dy)], c, c)
        d.rectangle([x - 1, min(y - 4 * dy, y - 8 * dy), x + 1, max(y - 4 * dy, y - 8 * dy)], c)


def grid(d, x0=1, y0=2, x1=18, y1=15, head=BLUE):
    d.rectangle([x0, y0, x1, y1], WHITE, BLACK)
    d.rectangle([x0 + 1, y0 + 1, x1 - 1, y0 + 3], head)
    for y in range(y0 + 4, y1, 3):
        d.line([(x0, y), (x1, y)], DGREY)
    for x in range(x0 + 6, x1, 6):
        d.line([(x, y0), (x, y1)], DGREY)
    d.rectangle([x0, y0, x1, y1], None, BLACK)


def calendar(d):
    d.rectangle([2, 3, 17, 16], WHITE, BLACK)
    d.rectangle([3, 4, 16, 6], RED)
    for x in 5, 13:
        d.rectangle([x, 1, x + 1, 4], DGREY)


def folder(d, x=1, y=3, c=YELLOW):
    d.polygon([(x, y), (x + 5, y), (x + 7, y + 2), (x + 15, y + 2), (x + 15, y + 12), (x, y + 12)], DYELLOW, BLACK)
    d.rectangle([x + 1, y + 5, x + 14, y + 11], c)


def disk(d, x=2, y=1):
    d.rectangle([x, y, x + 15, y + 15], BLUE, BLACK)
    d.rectangle([x + 4, y, x + 11, y + 5], GREY, BLACK)
    d.rectangle([x + 9, y + 1, x + 10, y + 3], BLACK)
    d.rectangle([x + 3, y + 8, x + 12, y + 15], WHITE, BLACK)
    d.line([(x + 5, y + 10), (x + 10, y + 10)], DGREY)
    d.line([(x + 5, y + 12), (x + 10, y + 12)], DGREY)


def bars(d, x, y, *h):
    for i, k in enumerate(h):
        d.rectangle([x + 5 * i, y - k, x + 5 * i + 3, y], (RED, GREEN, BLUE, YELLOW)[i], BLACK)


def pencil(d, c=YELLOW):
    d.polygon([(15, 1), (18, 4), (8, 14), (5, 11)], c, BLACK)
    d.polygon([(5, 11), (8, 14), (3, 16)], WHITE, BLACK)


@icon
def clear(d):                                   # a list, and all of it goes
    d.rectangle([3, 1, 13, 16], WHITE, BLACK)
    for y in range(4, 15, 3):
        d.line([(5, y), (11, y)], DGREY)
    d.line([(9, 8), (17, 16)], RED, 2)
    d.line([(17, 8), (9, 16)], RED, 2)


# ---- files ----
@icon
def new(d): paper(d); star(d, 15, 13)


@icon
def open(d):
    d.polygon([(1, 3), (6, 3), (8, 5), (15, 5), (15, 15), (1, 15)], DYELLOW, BLACK)
    d.polygon([(4, 8), (19, 8), (15, 15), (1, 15)], YELLOW, BLACK)


@icon
def save(d): disk(d)


@icon
def print_(d):
    d.rectangle([5, 1, 14, 7], WHITE, BLACK)
    d.rectangle([1, 6, 18, 12], GREY, BLACK)
    d.rectangle([4, 10, 15, 16], WHITE, BLACK)
    d.line([(6, 12), (13, 12)], DGREY)
    d.line([(6, 14), (13, 14)], DGREY)
    d.point((16, 8), GREEN)


@icon
def folder_(d): folder(d)


# ---- editing ----
@icon
def cut(d):
    d.line([(6, 1), (12, 11)], BLACK, 2)
    d.line([(13, 1), (7, 11)], BLACK, 2)
    d.ellipse([3, 10, 8, 15], None, RED)
    d.ellipse([11, 10, 16, 15], None, RED)
    d.ellipse([4, 11, 7, 14], None, RED)
    d.ellipse([12, 11, 15, 14], None, RED)


@icon
def copy(d): paper(d, 2, 1, 9, 11); paper(d, 8, 5, 9, 11)


@icon
def paste(d):
    d.rectangle([2, 2, 14, 15], DYELLOW, BLACK)
    d.rectangle([5, 1, 11, 4], GREY, BLACK)
    paper(d, 8, 6, 9, 10)


def curl(d, turn):
    p = [(16, 14), (16, 9), (13, 6), (6, 6)]
    q = [(1, 6), (7, 1), (7, 11)]
    if turn:
        p, q = [[(19 - x, y) for x, y in l] for l in (p, q)]
    d.line(p, BLUE, 3)
    d.polygon(q, BLUE, BLUE)


@icon
def undo(d): curl(d, 0)


@icon
def redo(d): curl(d, 1)


@icon
def delete(d):
    d.line([(4, 3), (15, 14)], RED, 3)
    d.line([(15, 3), (4, 14)], RED, 3)


@icon
def add(d): cross(d, 9, 8)


@icon
def edit(d): pencil(d)


@icon
def find(d): lens(d)


@icon
def findin(d): folder(d, 0, 1); d.line([(14, 13), (18, 17)], BLACK, 2); d.ellipse([7, 5, 15, 13], CYAN, BLACK)


@icon
def wrap(d):
    d.line([(2, 3), (15, 3)], DGREY, 2)
    d.line([(2, 14), (7, 14)], DGREY, 2)
    d.line([(2, 8), (16, 8), (16, 13), (13, 13)], BLUE, 1)
    d.polygon([(10, 13), (13, 10), (13, 16)], BLUE)


@icon
def bold(d): (d.rectangle([5, 2, 7, 15], BLACK), d.rectangle([5, 2, 12, 3], BLACK), d.rectangle([5, 8, 12, 9], BLACK), d.rectangle([5, 14, 12, 15], BLACK), d.rectangle([12, 3, 14, 7], BLACK), d.rectangle([12, 9, 14, 14], BLACK))


@icon
def italic(d): d.line([(12, 2), (7, 15)], BLACK, 2); d.line([(9, 2), (15, 2)], BLACK, 2); d.line([(4, 15), (10, 15)], BLACK, 2)


@icon
def done(d): d.line([(3, 9), (7, 14), (16, 3)], DGREEN, 3)


@icon
def eye(d):
    d.polygon([(1, 9), (6, 4), (13, 4), (18, 9), (13, 14), (6, 14)], WHITE, BLACK)
    d.ellipse([6, 5, 13, 13], CYAN, BLACK)
    d.rectangle([8, 7, 11, 10], BLACK)


@icon
def help(d): d.arc([5, 1, 14, 9], 180, 80, BLUE, 3); d.rectangle([9, 9, 11, 11], BLUE); d.rectangle([9, 13, 11, 15], BLUE)


# ---- where to ----
@icon
def left(d): arrow(d, 3, 8, -1, 0)


@icon
def right(d): arrow(d, 16, 8, 1, 0)


@icon
def up(d): arrow(d, 9, 2, 0, -1)


@icon
def down(d): arrow(d, 9, 15, 0, 1)


@icon
def first(d): arrow(d, 5, 8, -1, 0); d.rectangle([2, 3, 3, 13], BLACK)


@icon
def last(d): arrow(d, 14, 8, 1, 0); d.rectangle([16, 3, 17, 13], BLACK)


@icon
def home(d):
    d.rectangle([4, 8, 15, 16], WHITE, BLACK)
    d.polygon([(1, 9), (9, 1), (10, 1), (18, 9)], RED, BLACK)
    d.rectangle([8, 11, 11, 16], DYELLOW, BLACK)


@icon
def again(d):
    d.arc([3, 2, 15, 14], 300, 170, BLUE, 3)
    d.arc([3, 2, 15, 14], 180, 250, BLUE, 3)
    d.polygon([(10, 0), (17, 1), (14, 7)], BLUE)


# ---- looking ----
@icon
def zoomin(d): lens(d); d.rectangle([5, 6, 10, 7], BLACK); d.rectangle([7, 4, 8, 9], BLACK)


@icon
def zoomout(d): lens(d); d.rectangle([5, 6, 10, 7], BLACK)


@icon
def zoomall(d):
    d.rectangle([5, 5, 14, 11], CYAN, BLACK)
    for x, y, a, b in (1, 1, 1, 1), (18, 1, -1, 1), (1, 15, 1, -1), (18, 15, -1, -1):
        d.line([(x, y), (x + 4 * a, y)], BLUE, 1)
        d.line([(x, y), (x, y + 4 * b)], BLUE, 1)
        d.line([(x, y), (x + 3 * a, y + 3 * b)], BLUE, 1)


@icon
def zoomsel(d):
    for i in range(1, 18, 3):
        d.line([(i, 1), (i + 1, 1)], BLACK)
        d.line([(i, 16), (i + 1, 16)], BLACK)
        d.line([(1, i), (1, i + 1)], BLACK)
        d.line([(18, i), (18, i + 1)], BLACK)
    small(d, 2, 8, -1, 0, BLUE)
    small(d, 17, 8, 1, 0, BLUE)


# ---- sound ----
@icon
def play(d): d.polygon([(5, 2), (15, 9), (5, 16)], GREEN, BLACK)


@icon
def stop(d): d.rectangle([4, 3, 15, 14], RED, BLACK)


@icon
def pause(d): d.rectangle([4, 3, 8, 14], YELLOW, BLACK); d.rectangle([11, 3, 15, 14], YELLOW, BLACK)


@icon
def loop(d):
    d.line([(4, 9), (4, 5), (13, 5)], DGREEN, 2)
    d.polygon([(12, 1), (17, 5), (12, 9)], DGREEN)
    d.line([(15, 8), (15, 13), (6, 13)], DGREEN, 2)
    d.polygon([(7, 9), (2, 13), (7, 17)], DGREEN)


# ---- tables ----
@icon
def table(d): grid(d)


@icon
def newrow(d): grid(d); d.rectangle([9, 7, 19, 17], WHITE); cross(d, 14, 12, DGREEN)


@icon
def sum(d): d.line([(15, 4), (15, 2), (4, 2), (10, 8), (4, 15), (15, 15), (15, 13)], BLACK, 2)


@icon
def money(d):
    d.ellipse([2, 1, 17, 16], YELLOW, BLACK)
    d.ellipse([4, 3, 15, 14], None, DYELLOW)
    d.line([(13, 5), (11, 4), (9, 5), (9, 11), (7, 12), (13, 12)], BLACK)
    d.line([(7, 8), (11, 8)], BLACK)


@icon
def percent(d): d.line([(15, 2), (4, 15)], BLACK, 2); d.ellipse([3, 2, 8, 7], WHITE, BLUE); d.ellipse([11, 10, 16, 15], WHITE, BLUE); d.ellipse([4, 3, 7, 6], None, BLUE); d.ellipse([12, 11, 15, 14], None, BLUE)


@icon
def places(d):                                  # .00
    d.rectangle([1, 12, 2, 13], RED)
    for x in 5, 13:
        d.ellipse([x, 4, x + 5, 13], None, BLACK)
        d.ellipse([x + 1, 4, x + 4, 13], None, BLACK)


@icon
def sort(d):
    for y, w in (2, 3), (6, 5), (10, 7), (14, 9):
        d.rectangle([1, y, 1 + w, y + 1], BLUE)
    small(d, 15, 16, 0, 1, DGREEN)
    d.rectangle([14, 2, 16, 8], DGREEN)


@icon
def filter(d): d.polygon([(2, 2), (17, 2), (11, 9), (11, 16), (8, 14), (8, 9)], CYAN, BLACK)


@icon
def bars_(d): bars(d, 3, 15, 7, 12, 9); d.line([(1, 16), (18, 16)], BLACK); d.line([(1, 1), (1, 16)], BLACK)


@icon
def lines(d): d.line([(1, 1), (1, 16), (18, 16)], BLACK); d.line([(3, 13), (7, 6), (11, 10), (17, 3)], RED, 2); d.line([(3, 9), (8, 12), (12, 5), (17, 11)], BLUE, 1)


@icon
def pie(d): d.pieslice([2, 1, 17, 16], 0, 360, BLUE, BLACK); d.pieslice([2, 1, 17, 16], 270, 20, RED, BLACK); d.pieslice([2, 1, 17, 16], 20, 110, YELLOW, BLACK)


@icon
def title(d):
    d.rectangle([1, 2, 18, 15], WHITE, BLACK)
    d.rectangle([5, 5, 14, 6], BLACK)
    d.rectangle([9, 5, 10, 12], BLACK)


# ---- people ----
def head(d, x, y, shirt):
    d.pieslice([x - 6, y + 7, x + 6, y + 21], 180, 360, shirt, BLACK)
    d.ellipse([x - 3, y, x + 3, y + 7], YELLOW, BLACK)


@icon
def person(d): head(d, 9, 2, BLUE); d.line([(3, 16), (15, 16)], BLACK)


@icon
def newperson(d): head(d, 7, 2, BLUE); d.line([(1, 16), (13, 16)], BLACK); cross(d, 15, 6, DGREEN)


@icon
def people(d): head(d, 14, 1, RED); head(d, 6, 3, BLUE)


@icon
def letter(d): d.rectangle([1, 3, 18, 14], WHITE, BLACK); d.line([(1, 3), (9, 10), (10, 10), (18, 3)], BLACK)


@icon
def cake(d):
    d.rectangle([2, 9, 17, 15], WHITE, BLACK)
    d.rectangle([3, 10, 16, 11], RED)
    for x in 5, 9, 13:
        d.line([(x, 5), (x, 8)], BLUE, 2)
        d.rectangle([x, 2, x + 1, 3], YELLOW)


# ---- a calendar ----
@icon
def today(d): calendar(d); d.rectangle([8, 9, 12, 13], BLUE, BLACK)


@icon
def month(d): calendar(d); [d.rectangle([x, y, x + 1, y + 1], DGREY) for x in range(5, 16, 3) for y in (9, 12)]


@icon
def week(d): calendar(d); [d.line([(x, 7), (x, 15)], DGREY) for x in (6, 10, 14)]; d.rectangle([7, 9, 9, 12], GREEN); d.rectangle([11, 8, 13, 10], BLUE)


@icon
def agenda(d): paper(d); [d.line([(6, y), (13, y)], BLUE) for y in (7, 10, 13)]


@icon
def tasks(d):
    for y in 1, 7, 13:
        d.rectangle([2, y, 5, y + 3], WHITE, BLACK)
        d.line([(8, y + 2), (17, y + 2)], DGREY)
    d.line([(2, 2), (4, 4), (8, 0)], DGREEN, 2)
    d.line([(2, 8), (4, 10), (8, 6)], DGREEN, 2)


@icon
def event(d): calendar(d); cross(d, 10, 11, DGREEN)


# ---- a database ----
@icon
def query(d): grid(d, 0, 1, 12, 14); d.line([(14, 13), (18, 17)], BLACK, 2); d.ellipse([6, 5, 15, 14], CYAN, BLACK)


@icon
def form(d):
    d.rectangle([1, 1, 18, 16], GREY, BLACK)
    for y in 4, 8:
        d.line([(3, y + 1), (6, y + 1)], BLACK)
        d.rectangle([8, y - 1, 16, y + 2], WHITE, BLACK)
    d.rectangle([6, 12, 13, 14], GREEN, BLACK)


@icon
def report(d): paper(d, 3, 0, 13, 17); bars(d, 6, 14, 5, 8); [d.line([(5, y), (10, y)], DGREY) for y in (3, 5)]


@icon
def design(d): grid(d); pencil(d, RED)


@icon
def link(d):
    d.rectangle([0, 1, 7, 8], WHITE, BLACK); d.rectangle([1, 2, 6, 3], BLUE)
    d.rectangle([12, 9, 19, 16], WHITE, BLACK); d.rectangle([13, 10, 18, 11], BLUE)
    d.line([(8, 5), (10, 5), (10, 13), (11, 13)], RED, 1)


# ---- copies of folders ----
@icon
def backup(d): disk(d, 4, 2); small(d, 16, 9, 0, 1, YELLOW)


@icon
def restore(d): disk(d, 4, 2); small(d, 16, 1, 0, -1, GREEN)


@icon
def verify(d): disk(d, 1, 1); d.line([(9, 11), (12, 15), (18, 6)], GREEN, 3)


# ---- comparing ----
@icon
def difnext(d): [d.line([(1, y), (8, y)], DGREY) for y in (2, 5, 14)]; d.rectangle([1, 8, 8, 11], YELLOW, BLACK); small(d, 14, 13, 0, 1, BLUE)


@icon
def difprev(d): [d.line([(1, y), (8, y)], DGREY) for y in (2, 5, 14)]; d.rectangle([1, 8, 8, 11], YELLOW, BLACK); small(d, 14, 4, 0, -1, BLUE)


@icon
def toright(d): d.rectangle([13, 1, 18, 15], WHITE, BLACK); d.rectangle([0, 1, 4, 15], YELLOW, BLACK); small(d, 12, 8, 1, 0, DGREEN)


@icon
def toleft(d): d.rectangle([1, 1, 6, 15], WHITE, BLACK); d.rectangle([15, 1, 19, 15], YELLOW, BLACK); small(d, 7, 8, -1, 0, DGREEN)


@icon
def swap(d): small(d, 16, 5, 1, 0, BLUE); d.rectangle([4, 4, 12, 6], BLUE); small(d, 3, 12, -1, 0, RED); d.rectangle([7, 11, 15, 13], RED)


@icon
def folders(d): folder(d, 0, 0, YELLOW); folder(d, 4, 4, YELLOW)


# ---- drawing ----
@icon
def pen(d): pencil(d)


@icon
def line(d): d.line([(3, 14), (16, 3)], BLACK, 2)


@icon
def frame(d): d.rectangle([3, 3, 16, 14], WHITE, BLACK); d.rectangle([4, 4, 15, 13], None, BLACK)


@icon
def filled(d): d.rectangle([3, 3, 16, 14], CYAN, BLACK)


@icon
def fill(d):
    d.polygon([(8, 2), (15, 9), (9, 15), (2, 8)], GREY, BLACK)
    d.polygon([(4, 9), (14, 9), (9, 14)], BLUE)
    d.arc([5, 0, 11, 9], 180, 330, BLACK)
    d.polygon([(16, 9), (18, 13), (17, 16), (15, 15), (15, 12)], BLUE)


@icon
def pickup(d): d.line([(3, 15), (12, 6)], BLACK, 3); d.line([(4, 14), (11, 7)], CYAN, 1); d.polygon([(10, 4), (14, 8), (18, 4), (15, 0)], DGREY, BLACK)


@icon
def colours(d):
    d.ellipse([1, 1, 18, 16], DYELLOW, BLACK)
    for x, y, c in (4, 6, RED), (8, 3, YELLOW), (13, 6, GREEN), (5, 11, BLUE):
        d.rectangle([x, y, x + 2, y + 2], c)


@icon
def options(d):
    for y, x in (3, 11), (8, 4), (13, 13):
        d.line([(1, y), (18, y)], BLACK)
        d.rectangle([x, y - 2, x + 2, y + 2], RED, BLACK)


# ---- programs ----
@icon
def run(d): d.polygon([(11, 0), (3, 9), (8, 9), (6, 17), (15, 7), (10, 7), (14, 0)], YELLOW, BLACK)


for a, b in ('PRINT_', 'PRINT'), ('FOLDER_', 'FOLDER'), ('BARS_', 'BARS'):
    im = all.pop(a)
    if b:
        all[b] = im
here = os.path.dirname(os.path.abspath(__file__))
for n, im in all.items():
    with os.fdopen(os.open(os.path.join(here, n + '.IMG'), os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o644), 'wb') as f:
        f.write(pack(im, 4))
if len(sys.argv) > 1:
    RGB = [(255,) * 3, (0,) * 3, (255, 0, 0), (0, 220, 0), (0, 0, 255), (0, 200, 200), (230, 230, 0), (220, 0, 220), (200,) * 3, (128,) * 3, (128, 0, 0), (0, 128, 0), (0, 0, 128), (0, 128, 128), (128, 128, 0), (128, 0, 128)]
    names = sorted(all)
    s = Image.new('RGB', (10 * 96, (len(names) + 9) // 10 * 78), (200,) * 3)
    d = ImageDraw.Draw(s)
    for i, n in enumerate(names):
        im = all[n].copy()
        im.putpalette([v for c in RGB for v in c])
        s.paste(im.convert('RGB').resize((60, 54), 0), (i % 10 * 96 + 18, i // 10 * 78 + 2))
        d.text((i % 10 * 96 + 20, i // 10 * 78 + 60), n, (0, 0, 0))
    s.save(sys.argv[1])
