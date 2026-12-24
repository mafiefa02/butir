import { useLocalSearchParams } from "expo-router";

import { ClassId } from "../analysis/index.ts";
import { ExamId } from "../storage/model.ts";

export const useExamId = () => ExamId.make(useLocalSearchParams<{ examId: string }>().examId);

export const useClassId = () => ClassId.make(useLocalSearchParams<{ classId: string }>().classId);
