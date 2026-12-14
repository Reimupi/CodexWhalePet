"""Prepare hand-only transitions from the user's original DeepSeek assets."""
import json
import sys
import shutil
from pathlib import Path

root = Path(__file__).resolve().parent
source = root / "model-source/Animation"
output = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root / "build-source"
target = output / "Resources/WhaleMaid/Animation"
target.mkdir(parents=True, exist_ok=True)

motions = {
    "thinking-in": "默认手切举手.motion3.json",
    "thinking-out": "举手切默认手.motion3.json",
    "working-in": "竖手指切出来动画.motion3.json",
    "working-out": "竖手指切回默认.motion3.json",
}
for name, original in motions.items():
    data = json.loads((source / original).read_text(encoding="utf-8-sig"))
    # These two curves alter the original model's overall appearance; the
    # gesture only needs the arm/hand controls. Keep the current face intact.
    data["Curves"] = [curve for curve in data["Curves"]
                      if curve["Id"] not in {"Param56", "Param57"}]
    data["Meta"]["CurveCount"] = len(data["Curves"])
    data["Meta"]["Loop"] = False
    (target / f"{name}.motion3.json").write_text(
        json.dumps(data, ensure_ascii=False, indent=2), encoding="utf-8")

bindings = {
    "thinking": {"enter": "Animation/thinking-in.motion3.json", "leave": "Animation/thinking-out.motion3.json"},
    "working": {"enter": "Animation/working-in.motion3.json", "leave": "Animation/working-out.motion3.json"},
    "approval": {"enter": "Animation/thinking-in.motion3.json", "leave": "Animation/thinking-out.motion3.json"},
}
(target.parent / "motion-bindings.json").write_text(
    json.dumps(bindings, indent=2), encoding="utf-8")

expressions = {
    "thinking": ["圈圈眼.exp3.json", "加载.exp3.json"],
    "working": ["爱心眼.exp3.json", "前倾.exp3.json", "脸红.exp3.json"],
}
expression_target = target.parent / "Exp3"
expression_target.mkdir(parents=True, exist_ok=True)
for expression in (source.parent / "Exp3").glob("*.exp3.json"):
    shutil.copy2(expression, expression_target / expression.name)
expression_bindings = {state: [f"Exp3/{name}" for name in names]
                       for state, names in expressions.items()}
(target.parent / "expression-bindings.json").write_text(
    json.dumps(expression_bindings, ensure_ascii=False, indent=2), encoding="utf-8")
