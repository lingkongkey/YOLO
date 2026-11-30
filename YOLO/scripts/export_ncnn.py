# -*- coding: utf-8 -*-
"""向后兼容入口：export_ncnn.py 现在是 export_model.py 的薄包装。"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from export_model import main
sys.exit(main())