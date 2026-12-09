import * as assert from "assert";
import { buildDocumentSelector } from "../../extension";

suite("Document Selector Test Suite", () => {
  test("serves luwu, luau and luwon by default", () => {
    assert.deepStrictEqual(buildDocumentSelector(["luwu", "luau", "luwon"]), [
      { language: "luwu", scheme: "file" },
      { language: "luwu", scheme: "untitled" },
      { language: "luau", scheme: "file" },
      { language: "luau", scheme: "untitled" },
      { language: "luwon", scheme: "file" },
      { language: "luwon", scheme: "untitled" },
      { language: "luwon-config", scheme: "file" },
      { language: "luwon-config", scheme: "untitled" },
    ]);
  });

  test("serves lua when it's listed", () => {
    assert.deepStrictEqual(buildDocumentSelector(["luwu", "lua"]), [
      { language: "luwu", scheme: "file" },
      { language: "luwu", scheme: "untitled" },
      { language: "lua", scheme: "file" },
      { language: "lua", scheme: "untitled" },
    ]);
  });

  test("leaves luau and luwon alone when they are dropped", () => {
    assert.deepStrictEqual(buildDocumentSelector(["luwu"]), [
      { language: "luwu", scheme: "file" },
      { language: "luwu", scheme: "untitled" },
    ]);
  });

  test("ignores an unknown extension", () => {
    assert.deepStrictEqual(buildDocumentSelector(["luwu", "moonscript"]), [
      { language: "luwu", scheme: "file" },
      { language: "luwu", scheme: "untitled" },
    ]);
  });

  test("attaches to nothing when every extension is dropped", () => {
    assert.deepStrictEqual(buildDocumentSelector([]), []);
  });
});
