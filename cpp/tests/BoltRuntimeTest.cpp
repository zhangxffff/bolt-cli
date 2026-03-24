#include "runtime/BoltRuntime.h"

#include "bolt/substrait/proto/substrait/plan.pb.h"

#include <gtest/gtest.h>

using namespace bytedance::bolt::tool::cli;
using namespace bytedance::bolt::tool::cli::runtime;

namespace {

::substrait::Plan makeProjectReadPlan() {
  ::substrait::Plan plan;
  auto* root = plan.add_relations()->mutable_root();
  root->add_names("expr");

  auto* project = root->mutable_input()->mutable_project();
  project->mutable_common()->mutable_emit()->add_output_mapping(0);
  project->add_expressions()->mutable_literal()->set_i64(1);

  auto* read = project->mutable_input()->mutable_read();
  read->mutable_base_schema()->mutable_struct_()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
  read->mutable_virtual_table()->add_values();
  return plan;
}

::substrait::Plan makeNamedTablePlan() {
  ::substrait::Plan plan;
  auto* root = plan.add_relations()->mutable_root();
  root->add_names("value");

  auto* read = root->mutable_input()->mutable_read();
  read->mutable_base_schema()->add_names("value");
  read->mutable_base_schema()->mutable_struct_()->add_types()->mutable_i64();
  read->mutable_base_schema()->mutable_struct_()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
  read->mutable_named_table()->add_names("data");
  return plan;
}

::substrait::Plan makeFetchNamedTablePlan() {
  ::substrait::Plan plan;
  auto* root = plan.add_relations()->mutable_root();
  root->add_names("value");

  auto* fetch = root->mutable_input()->mutable_fetch();
  fetch->mutable_count_expr()->mutable_literal()->set_i64(1);
  fetch->mutable_offset_expr()->mutable_literal()->set_i64(0);

  auto* read = fetch->mutable_input()->mutable_read();
  read->mutable_base_schema()->add_names("value");
  read->mutable_base_schema()->mutable_struct_()->add_types()->mutable_i64();
  read->mutable_base_schema()->mutable_struct_()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
  read->mutable_named_table()->add_names("data");
  return plan;
}

TEST(BoltRuntimeTest, executesValuesPlan) {
  BoltRuntime runtime;
  const auto result = runtime.execute(makeProjectReadPlan(), {});

  EXPECT_FALSE(result.schema.empty());
  ASSERT_EQ(1, result.rows.size());
  EXPECT_NE(std::string::npos, result.rows.front().find("1"));
}

TEST(BoltRuntimeTest, bindsNamedTableToLocalFileScan) {
  TableBinding binding;
  binding.name = "data";
  binding.path = "/tmp/data.parquet";
  const auto boundPlan = bindNamedTablesToLocalFiles(
      makeNamedTablePlan(), {binding});

  ASSERT_EQ(1, boundPlan.relations_size());
  ASSERT_TRUE(boundPlan.relations(0).has_root());
  const auto& read = boundPlan.relations(0).root().input().read();
  EXPECT_FALSE(read.has_named_table());
  ASSERT_TRUE(read.has_local_files());
  ASSERT_EQ(1, read.local_files().items_size());
  EXPECT_EQ("/tmp/data.parquet", read.local_files().items(0).uri_file());
  EXPECT_TRUE(read.local_files().items(0).has_parquet());
}

TEST(BoltRuntimeTest, normalizesFetchLiteralExpressions) {
  TableBinding binding;
  binding.name = "data";
  binding.path = "/tmp/data.parquet";
  const auto boundPlan = bindNamedTablesToLocalFiles(
      makeFetchNamedTablePlan(), {binding});

  const auto& fetch = boundPlan.relations(0).root().input().fetch();
  EXPECT_EQ(1, fetch.count());
  EXPECT_FALSE(fetch.has_count_expr());
  EXPECT_EQ(0, fetch.offset());
  EXPECT_FALSE(fetch.has_offset_expr());
  ASSERT_TRUE(fetch.input().read().has_local_files());
}

} // namespace
