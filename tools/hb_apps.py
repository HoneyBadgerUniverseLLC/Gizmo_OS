"""Small shared-state applications for the HB Link room, no external services."""
import re
from itertools import combinations

NODES = ("mac", "pico", "gizmo", "mellivora")
WINS = ((0,1,2),(3,4,5),(6,7,8),(0,3,6),(1,4,7),(2,5,8),(0,4,8),(2,4,6))
MAX_REV = 999999

def revision(raw):
    if not re.fullmatch(r"[0-9]{1,6}", raw):
        raise ValueError("bad revision")
    return int(raw)

class Apps:
    def __init__(self):
        self.games = {tuple(p): [list("........."), 0] for p in combinations(NODES, 2)}
        self.nim = [15, 0, 0, "-"]  # pile, turn, revision, winner
        self.life = [set(), 0, 0]   # 8x8 cells, generation, revision
        self.tally = [0, 0]
        self.notes = {n: "" for n in NODES}
        self.note_rev = {n: 0 for n in NODES}

    @staticmethod
    def winner(board):
        for a,b,c in WINS:
            if board[a] != "." and board[a] == board[b] == board[c]:
                return board[a]
        return "draw" if "." not in board else "-"

    def handle(self, args):
        if not args: raise ValueError("missing app")
        app, *a = args
        if app == "help" and not a:
            return "HB APPS 1: ttt nim life tally note"
        if app == "ttt":
            if len(a) not in (2,5) or a[0] == a[1]:
                raise ValueError("ttt NODE NODE [ACTOR REV CELL]")
            pair = tuple(n for n in NODES if n in a[:2])
            if pair not in self.games: raise ValueError("bad players")
            board, rev = self.games[pair]
            win = self.winner(board)
            turn = pair[board.count("X") != board.count("O")]
            if len(a) == 5:
                actor, expected, cell = a[2:]
                if revision(expected) != rev: raise ValueError("stale revision")
                if win != "-" or actor != turn or not re.fullmatch("[1-9]",cell):
                    raise ValueError("invalid turn")
                i = int(cell)-1
                if board[i] != ".": raise ValueError("occupied")
                board[i] = "X" if actor == pair[0] else "O"
                rev += 1
                self.games[pair][1] = rev
                win = self.winner(board)
                turn = pair[board.count("X") != board.count("O")]
            return f"TTT {pair[0]}=X {pair[1]}=O r{rev}\n{''.join(board[:3])}\n{''.join(board[3:6])}\n{''.join(board[6:])}\n" + (f"turn {turn}" if win=="-" else f"result {win}")
        if app == "nim":
            pile, turn, rev, winner = self.nim
            if a:
                if len(a)!=3 or a[0]!=NODES[turn] or winner!="-" or revision(a[1])!=rev or not re.fullmatch("[1-3]",a[2]) or int(a[2])>pile:
                    raise ValueError("invalid nim move")
                pile-=int(a[2]); rev+=1
                if not pile: winner=a[0]
                turn=(turn+1)%3
                self.nim[:]=[pile,turn,rev,winner]
            return f"NIM r{rev} stones {pile} "+(f"turn {NODES[turn]}" if winner=="-" else f"winner {winner}")
        if app == "life":
            cells, gen, rev = self.life
            if a:
                if len(a) not in (3,4) or a[0] not in NODES or revision(a[1])!=rev or rev>=MAX_REV:
                    raise ValueError("invalid life revision")
                if a[2]=="step" and len(a)==3:
                    cells={(x,y) for y in range(8) for x in range(8)
                           if (count:=sum((x+dx,y+dy) in cells for dx in (-1,0,1) for dy in (-1,0,1) if dx or dy))==3
                           or count==2 and (x,y) in cells}
                    gen+=1
                elif a[2]=="toggle" and len(a)==4 and re.fullmatch("[0-7][0-7]",a[3]):
                    cell=tuple(map(int,a[3])); cells.symmetric_difference_update({cell})
                else: raise ValueError("bad life operation")
                rev+=1; self.life[:]=[cells,gen,rev]
            return f"LIFE r{rev} g{gen} pop {len(cells)}\n"+"\n".join("".join("#" if (x,y) in cells else "." for x in range(8)) for y in range(8))
        if app == "tally":
            value, rev = self.tally
            if a:
                if len(a)!=3 or a[0] not in NODES or revision(a[1])!=rev or rev>=MAX_REV or a[2] not in ("plus","minus"):
                    raise ValueError("invalid tally operation")
                value+=1 if a[2]=="plus" else -1
                rev+=1; self.tally[:]=[value,rev]
            return f"TALLY r{rev} value {value}"
        if app == "note":
            if len(a) not in (1,3) or a[0] not in NODES:raise ValueError("bad note")
            node=a[0]
            if len(a)==3:
                if revision(a[1])!=self.note_rev[node] or self.note_rev[node]>=MAX_REV or not re.fullmatch(r"[A-Za-z0-9_.~-]{1,32}",a[2]):
                    raise ValueError("invalid note")
                self.notes[node]=a[2];self.note_rev[node]+=1
            return f"NOTE {node} r{self.note_rev[node]} {self.notes[node] or 'EMPTY'}"
        raise ValueError("unknown app")
