import sys, os
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def build():
    from models import seaside1, seaside2
    return seaside1.build() + seaside2.build()
