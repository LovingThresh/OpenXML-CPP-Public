## Summary / 变更摘要

<!-- Describe what changed and why. Link related issues (e.g., Fixes #123). -->

## Change Type / 变更类型

- [ ] Bug fix / 缺陷修复
- [ ] Compatibility fix / 文档兼容性修复
- [ ] New feature or operation / 新功能或操作
- [ ] Performance improvement / 性能优化
- [ ] Refactor / 重构
- [ ] Documentation / 测试或文档
- [ ] Build / CI / Packaging

## Verification / 自检清单

- [ ] `python tools/check_policy.py` passes locally
- [ ] Relevant tests (`ctest`, binding tests, or codegen tests) pass locally
- [ ] If public headers, ABI exports, or `spec/openxml_v4.idl.yaml` changed, `python -B tools/audit_boundary.py --build <build-dir> --library <lib-path>` passes
- [ ] No hand-edited files under `generated/`
- [ ] No exceptions, RTTI, or direct `std::thread` added inside `engine/`
- [ ] No third-party or protocol types leaked into `OpenXML::C`
- [ ] Commit messages follow Conventional Commits (`<= 72` chars, lowercase, no trailing period)

## Dual-License Contribution Agreement / 双许可贡献确认

- [ ] I agree to the [CLA](https://github.com/LovingThresh/OpenXML-CPP-Public/blob/main/CLA.md) and confirm I have the right to submit this contribution under the project's dual license ([LICENSE](https://github.com/LovingThresh/OpenXML-CPP-Public/blob/main/LICENSE) and [LICENSE-AGPL-3.0](https://github.com/LovingThresh/OpenXML-CPP-Public/blob/main/LICENSE-AGPL-3.0)). / 我同意 [CLA](https://github.com/LovingThresh/OpenXML-CPP-Public/blob/main/CLA.md)，有权提交本贡献并同意按项目双许可协议（GNU AGPL v3.0 / 商业授权）分发。
